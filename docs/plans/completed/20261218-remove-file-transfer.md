# Remove file transfer

## Overview

nxvnc still carries the UltraVNC file transfer (FT): about 2,000 lines in `vncclient.cpp`, the impersonation
worker, busy gates in the desktop thread, the desktop sink and the clipboard paths, four INI keys, a group on the
Input page of the settings app, and the minizip-ng dependency. The user does not need FT. This plan removes all of
it. One small stub stays on the wire, so that an UltraVNC viewer whose user clicks File Transfer gets a refusal and
keeps the session.

"Each task is green" means `make -j8 all` and `make test` pass after the task, and the warning pass
(the compile line again with `-Wall -Wextra -fsyntax-only`, without `-w`) shows no new warnings in the changed files.

## Decisions

- **Remove FT completely** (user). No setting, no hidden code path.
- **Narrow refusal stub** (user, from Codex's review of the framing). `case rfbFileTransfer:` reads the 11 header
  bytes after the type and accepts only permission requests with `length == 0`:
  - `rfbAbortFileTransfer` with `contentParam == 0` → reply `rfbAbortFileTransfer`
  - `rfbAbortFileTransfer` with `contentParam != 0` → reply `rfbFileTransferAccess` (upstream viewer
    `RequestPermission` sends `contentParam` 3)
  - `rfbFileTransferAccess` → reply `rfbFileTransferAccess`

  Each reply is a new zeroed 12-byte `rfbFileTransferMsg` with `size = -1` ("denied"). A short read, a failed send,
  `length != 0` or any other subtype closes the session. Only the send runs under `GetUpdateLock()`; that lock is
  shared with the desktop, so no blocking read happens while it is held.
- **No generic drain** (ruled out). FT framing is not uniform: `rfbFileTransferOffer` adds a `CARD32` after the
  body, a delta `rfbFilePacket` with `size == 2` has no body although `length` is not 0, and the viewer's
  `FinishFileSending` sends `rfbEndOfFile` with an uninitialized `length`. Reading `length` bytes and discarding them
  would desync the stream. A silent drain with no reply was also ruled out: the viewer's permission dialog then
  waits forever.
- **Hard removal (unknown message → disconnect) ruled out** (user): the viewer's File Transfer button would drop the session.
- **No FT version negotiation.** `rfbEncodingFTProtocolVersion` is skipped like the two chat encodings, so
  `SetEncoding` keeps the current encoder. `rfbUltraVNC` auth does not change, so the viewer still shows its FT
  button and gets the refusal.
- **Keepalive clamp goes** (user). `KeepAliveInterval` is no longer limited to `FileTransferTimeout - 1`; it is
  used as written.
- **`rfbproto.h` keeps its FT names** (user), as the description of what a viewer can send. A comment at the FT
  block says that nxvnc does not support file transfer and only refuses the permission request.
- **Host unit test for the refusal decision** (user). The decision lives in a header-only
  `winvnc/winvnc/FileTransferRefusal.h`, like `HostRules.h`. `vncClientThread::run` reads, calls it and sends.
  The pure function cannot catch a caller that ignores "close" or sends the wrong buffer; the Windows protocol
  checks in Post-Completion cover that.
- **Old INI keys stay** in existing files. `save()` edits a copy and writes only keys it knows, so
  `FileTransferEnabled`, `FTUserImpersonation`, `FileTransferRoot` and `FileTransferTimeout` stay untouched and
  unread. Removing them on save would be a write the admin did not ask for.
- **One commit for each task, directly on main.**

## Non-obvious facts from discovery

- **Host layout of `rfbFileTransferMsg`.** `winvnc/winvnc/rfb.h` makes `CARD32` an `unsigned long`, which is 8
  bytes on macOS, so the struct is 24 bytes on the host and a field-only test would pass against the wrong layout.
  The test defines `CARD8/16/32` as `std::uint8_t/16_t/32_t`, includes `../rfb/rfbproto.h` once, then the decision
  header. The header has `static_assert(sizeof(rfbFileTransferMsg) == sz_rfbFileTransferMsg)` and does not include
  `rfbproto.h` itself: that file has no include guard. The pattern rule in the Makefile tracks only the `.cpp`, so the
  test target lists the header and `rfb/rfbproto.h` as prerequisites.
- **The direct `rfbFileTransferAccess` case is commented out today.** The active permission handshake is the
  "old method" branch under `rfbAbortFileTransfer` when no transfer runs.
- **`CheckFTDesktop` is also the ordinary desktop switch** at the start of each `vncClientThread::run` loop. Only
  its general part stays: if `desktopSelector::InputDesktopSelected() == 0` and `SelectDesktop(NULL, &input_desktop)`
  fails, break. The test must stay `== 0`; the function can also return 2. The thread-token checks exist only for FT
  impersonation.
- **The busy gates protect only FT state.** `vncServer::IsThereFileTransBusy` releases `m_clientsLock` before it
  returns and tests only `vncClient::IsFileTransBusy`. Remove the FT condition and keep the rest:
  - `vncClientUpdateThread::run_undetached`: keep the braces of the clipboard block. Its inner `omni_mutex_lock l`
    would otherwise collide with the outer `l`.
  - `DesktopWndProc` WM_DRAWCLIPBOARD: the desktop, setting-viewer, owner, active and update-lock guards and the
    chain forwarding stay.
  - `handle_display_change`: two gates; the update lock stays.
  - clipRequest/clipNotify: `fViewOnly` on clipNotify stays.
- **`ThreadHandleCompressFolder`** is set only by `CreateThread(... CompressFolder ...)` in
  `filetransferrequestPart1`. Its waits in `run` and `~vncClient` cover no other worker. The `m_updatethread`
  kill/join, the input release and the desktop restore in `run` stay.
- **Impersonation.** `DoFTUserImpersonation`, `UndoFTUserImpersonation`, `m_hPToken` and the compression worker
  context are FT-only. `vncServer::m_impersonationtoken`, `DesktopUsersToken` (credentials.cpp, used by
  HelperFunctions and cadthread) and `processHelper::CurrentUser` / `IsWSLocked` (used by
  `FilterClients_Ask_Permission`) stay.
- **Why closing the refused FT dialog is safe.** The upstream viewer starts at `FT_PROTO_VERSION_2`; only the
  server's `rfbFileTransferProtocolVersion` message raises it. Below version 3, `StartFTSession` and `EndFTSession`
  send nothing, so closing the dialog sends no `rfbFileTransferSessionEnd`, which the stub would treat as "close".
  If the version message ever comes back, closing the FT dialog drops the session.
- **FT helpers that neither the compiler nor a name grep finds.** In `vncclient.cpp`: `DeleteFileOrDirectory`,
  `replaceFile`, `AddDirPrefixAndSuffix`, `isDirectory`, `isDirectoryTransfer` (and its forward declaration),
  `SplitTransferredFileNameAndDate`, `get_real_filename`, `MakeLongPath`, `FtFolderZipNameOk`, `FtRandomName`, the
  `PGETDISKFREESPACEEX` typedef, `vncServer::IsClient` (only the tray FT handler calls it), and the unused
  `vncClient::desktopUsersToken` pointer with its forward declaration (the `DesktopUsersToken` class stays).
- **The "yak!'s File transfer patch"** in `vncclient.cpp` maps `strchr`/`strrchr` to `_mbschr`/`_mbsrchr` for all
  code below it. After FT goes, the only user left is `strchr(desktopname, '.')` in `vncClientThread::run`. '.' is never a
  DBCS trail byte, so the macros and `<mbstring.h>` go.
- **`m_fClientSupportsUnicode`** is read only by `SendFileChunk` and `UnzipPossibleDirectory`. `infoMsgIsUtf8`,
  keyboard Unicode and extended clipboard do not use it.
- **Keepalive send.** The only call of `SendKeepAlive` without force is in the FT packet handler. After it goes, the
  elapsed-time test in `SendKeepAlive` is unreachable, and its `DWORD` milliseconds conversion could wrap a large
  interval to 0 now that the clamp is gone. `bForce` and the elapsed test go; the send happens unless the configured
  interval is 0. `VSocket::GetLastSentTick`, `m_LastSentTick` and its writes then have no reader.
- **`IDD_FORM_input_FT` is the whole Input page** (`PageTemplates`, `resource.h`, `nxvnc-settings.rc`), not an FT
  dialog. The FT group is below "Keyboard and mouse" (including Force cursor shape), so nothing moves. The ID becomes
  `IDD_FORM_input`.
- **minizip-ng is in `DEPS_CONFIG`.** Removing it changes the dependency directory name, so the first build after
  that task rebuilds zlib, zstd, libjpeg-turbo and xz once.
- **`SendCacheZip`, the cache buffers and zlib** are not FT; they stay. The `sendbuffer` setting stays at 8192; only
  its FT comment goes.

## Tandem

| Task | Writer | Reviewer |
|---|---|---|
| 1 | claude | codex |
| 2 | claude | codex |
| 3 | codex | claude |
| 4 | claude | codex |
| 5 | codex | claude |

⚠️ The plan says "one commit for each task, directly on main". The tandem run works on the branch
`remove-file-transfer` instead, one commit per task; finalize merges it.

## Implementation Steps

### Task 1: Refusal stub on the wire

Server, network input; host tests; Makefile.

The stub replaces the FT body of the message loop. The old FT helpers stay compiled but become unreachable; Task 2
removes them.

**Files:**
- Create: `winvnc/winvnc/FileTransferRefusal.h`
- Create: `tests/file_transfer_refusal_test.cpp`
- Modify: `winvnc/winvnc/vncclient.cpp`, `winvnc/winvnc/vncclient.h`
- Modify: `Makefile`

- [x] `FileTransferRefusal.h` implements the decision table above, with the size `static_assert`
- [x] `case rfbFileTransfer:` in `vncClientThread::run` is the stub: read the rest of the header, decide, send the
  reply under `GetUpdateLock()` or close the session. The end-of-loop `UndoFTUserImpersonation` and the upload
  resume block stay until Task 2; nothing sets their state any more
- [x] `rfbEncodingFTProtocolVersion` is skipped with the chat encodings; `need_ft_version_msg`, `SendFTProtocolMsg`
  and the assignment to `m_fClientSupportsUnicode` go (the member stays until Task 2, its readers do)
- [x] `make_temp_filename` and `FtTimestampOk` go: their only callers were in the replaced case, so they would warn
- [x] host test: the reply buffer is filled with a nonzero pattern before each call, and all 12 bytes are compared
  with an independently built expected reply (so a reply copied from the request fails on `contentParam`); requests
  use nonzero `size` and nonzero `contentParam` (3 and another value) where the table allows; all 256 subtypes at
  `length == 0` (unnamed values included); `length != 0` on all three accepted rows, including a high-bit-only value
- [x] `HOST_TESTS` includes the test, with the header and `rfb/rfbproto.h` as prerequisites
- [x] `CLAUDE.md`, `README.md` and `.revmux/profile.md` name the refusal test where they list what `make test` covers
- [x] `make test` and `make -j8 all` pass; warning pass on `vncclient.cpp`
- ➕ `Refuse` reads the fields in wire byte order: each test (zero, nonzero, all ones) is order-independent, so
  the header needs no swap macros and the host test builds requests as raw bytes

### Task 2: Remove FT from the server

Server: client thread, update thread, desktop thread, desktop sink, tray window, server object.

Everything FT in `vncClient` goes: transfer helpers, delta checksums, directory zip, FT event hooks,
`ValidateFileTransferPath`, `FtDrain`, `FtFileNameStartsWith`, temp-name helpers, impersonation and its worker
context, `fFTRequest`, `m_OrigSourceDirectoryName`, `FT_PROTO_VERSION_*`, all FT members. Keep `SendKeepAlive`,
`SendServerStateUpdate`, `SendMonitorInfo`, `NotifyExtendedClipboardSupport`, `RequestInputStateUpdate` and
`IsLoopbackAddress`, which sit among the FT code.

**Files:**
- Modify: `winvnc/winvnc/vncclient.cpp`, `winvnc/winvnc/vncclient.h`
- Modify: `winvnc/winvnc/vncserver.cpp`, `winvnc/winvnc/vncserver.h`
- Modify: `winvnc/winvnc/vncdesktopthread.cpp`, `winvnc/winvnc/vncdesktopsink.cpp`
- Modify: `winvnc/winvnc/vncmenu.cpp`, `winvnc/winvnc/HelperFunctions.cpp`, `winvnc/winvnc/HelperFunctions.h`
- Modify: `.revmux/profile.md`

- [x] the loop head of `vncClientThread::run` does only the general desktop switch (`== 0` test); `CheckFTDesktop`
  goes
- [x] the FT code and members of `vncClient` listed above are gone, with the hidden helpers and the `strchr`
  macros from the discovery notes; `vncclient.h` no longer includes `MiniZipNG.h` (else Task 4 does not build)
- [x] the `ThreadHandleCompressFolder` waits in `run` and `~vncClient` go; the update-thread join stays
- [x] `IsFileTransBusy` / `IsThereFileTransBusy` and all their gates go, with the boundaries in the discovery notes
- [x] `FileTransferSendPacketMessage` goes from vncmenu and HelperFunctions, and `vncServer::IsClient` with it
- [x] `.revmux/profile.md` no longer says FT stays
- [x] `make -j8 all` and `make test` pass; warning pass on every changed file

### Task 3: Remove FT settings and the settings app group

Settings (shared by server and settings app); settings app UI; README.

**Files:**
- Modify: `winvnc/winvnc/SettingsManager.cpp`, `winvnc/winvnc/SettingsManager.h`
- Modify: `winvnc/winvnc/PropertiesDialog.cpp`, `winvnc/winvnc/nxvnc-settings.rc`, `winvnc/winvnc/resource.h`
- Modify: `README.md`

- [x] `FileTransferEnabled`, `FTUserImpersonation`, `FileTransferRoot`, `FileTransferTimeout` are gone from
  `SettingsManager` (members, accessors, defaults, `load`, `writeSettings`)
- [x] the keepalive clamp goes from `load` and `setkeepAliveInterval`
- [x] the Input page has no "File transfer" group; `IDC_FILETRANSFER` and `IDC_FTUSERIMPERSONATION_CHECK` are gone
  from rc, `resource.h`, `DlgInitDialog` and `collectTab`; `IDD_FORM_input_FT` is renamed `IDD_FORM_input`
- [x] README: no "disables file transfer" in safe defaults, no `FileTransferEnabled=0` row
- [x] `make -j8 all` and `make test` pass; warning pass on the changed `.cpp` files
- ➕ The Input page keeps resource number 1263. The unused definition of `IDD_FORM_input` at 1262 was removed
  so the page could use that name.

### Task 4: Remove dead helpers and minizip-ng

Common helpers, socket layer, build, protocol header.

**Files:**
- Delete: `common/ZipUnzip/`
- Modify: `Makefile`
- Modify: `common/win32_helpers.cpp`, `common/win32_helpers.h`
- Modify: `winvnc/winvnc/vsocket.cpp`, `winvnc/winvnc/vsocket.h`
- Modify: `winvnc/winvnc/vncclient.cpp`, `winvnc/winvnc/vncclient.h`
- Modify: `rfb/rfbproto.h`
- Modify: `winvnc/winvnc/SettingsManager.cpp` (sendbuffer comment)

- [x] minizip-ng is gone from the Makefile (version vars, fetch rule, `DEP_LIBS`, `DEPS_CONFIG`, sources)
- [x] `win32_helpers`: `close_handle`, `PrefixLongPathW`, `MoveDirLog`, `MoveDirContentsIntoImpl`,
  `MoveDirContentsInto`, `IsSafeFileNameW`, `IsSafeRelativePathW`, `IsDirectChildPathW` and the zip comment go;
  `DynamicFn`, window data and message boxes stay
- [x] `vsocket`: `SetSendTimeout`, `SetRecvTimeout`, their IPv4/IPv6 variants, `ReadSelect`, `ReadSelectIPV4`,
  `ReadSelectIPV6`, `ReadSelectSock`, `GetLastSentTick` and `m_LastSentTick` go; the `SetTimeout` chain stays
- [x] `SendKeepAlive` has no `bForce` and no elapsed test; it sends unless the interval is 0
- [x] `rfbproto.h` has the "not supported" comment at the FT block; `FT_RECV_TIMEOUT` and `KEEPALIVE_HEADROOM` go
  if nothing uses them
- [x] `make -j8 all` (dependencies rebuild once) and `make test` pass; warning pass on every changed file
- ➕ The sendbuffer default also loses its "ethernet packet 1500 - 40 - 8" comment: it explained the old 1452,
  not the 8192 that stays, and read wrong once the FT line under it was gone

### Task 5: Final sweep

- [x] move this plan to `docs/plans/completed/` first, so the sweep does not match it
- [x] `git grep -i` on tracked files, outside `docs/plans/completed/`, for `FileTransfer`, `file transfer`, `FTUser`,
  `ftTimeout`, `IsFileTransBusy`, `IsThereFileTransBusy`, `FT_PROTO_VERSION_`, `FTProtocolVersion`, `CheckFTDesktop`,
  `ThreadHandleCompressFolder`, `IDD_FORM_input_FT`, `MiniZip`, `m_fFile`, `isDirectory`, `replaceFile`,
  `DeleteFileOrDirectory`, `_mbschr`, `rfbZipDirectoryPrefix`, `rfbPartialFilePrefix`; and, case-sensitive and
  separately (case-insensitive it matches "after"), `git grep -nE 'Ft[A-Z]'`. Allowed hits:
  `rfb/rfbproto.h`, `FileTransferRefusal.h`, its test, the stub, the encoding skip in `vncClientThread::run`, the
  Makefile test target, the `make test` lines in `CLAUDE.md`, `README.md` and `.revmux/profile.md`, and the
  `SettingsManager::writeSettings` comment that names `FileTransferRoot` as a key kept in the copy

## Post-Completion

Check on a Windows machine once after Task 4. If something fails, bisect over Tasks 1–4.

- UltraVNC viewer, File Transfer button: the viewer shows that FT is not allowed, and the session keeps working
  (screen updates, input). Close the FT window, open it again: still refused, session still works.
- Raw protocol (a small script against a loopback instance): each of the three permission requests, followed at
  once by a framebuffer update request on the same connection, gets the denial and then a normal update. The session
  closes on a partial header at EOF, on a permission request with `length != 0`, and on an unsupported subtype with
  `length == 0`.
- A SetEncodings with the FT pseudo-encoding placed before the first real encoder gets no FT version message, and
  that encoder is used (after the first real encoder `SetEncoding` is bypassed, which would hide the bug).
- Clipboard text in both directions while connected. With an extended-clipboard viewer in view-only mode, a
  clipNotify gets no clipRequest back.
- Change the resolution while connected: the display restarts.
- Service mode: connect at the logon screen and after login; the input desktop switch works.
- Settings app: the Input page shows only "Keyboard and mouse". Saving keeps old FT keys that are already in the INI.
- Keepalive, with a viewer that negotiates `rfbEncodingServerState` and `rfbEncodingEnableKeepAlive`:
  - `KeepAliveInterval` above 29 in the INI is advertised as written, the first keepalive is sent, and the viewer
    stays connected
  - the same value entered on the settings page, saved and reopened, shows unchanged (`setkeepAliveInterval`)
  - a keepalive from the viewer gets a reply at a positive interval
  - at 0, neither the first keepalive nor a reply is sent
