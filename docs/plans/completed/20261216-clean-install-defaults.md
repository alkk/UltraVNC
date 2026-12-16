# Clean install defaults

## Overview

A clean install must be safe on a host where the only expected client is local (the NetXMS agent tunnels VNC to loopback). New code defaults:

| INI key (`[admin]`) | Old | New |
|---|---|---|
| `LoopbackOnly` | 0 | 1 |
| `AuthRequired` | 1 | 0 |
| `FileTransferEnabled` | 1 | 0 |
| `AutoPortSelect` | 1 | 0 (fixed `PortNumber=5900`) |
| `IdleInputTimeout` | 0 | 300 |
| `BlankOnConnect` (new) | — | 1 |

Setup no longer generates a random password: without `/setpasswd` the server has no password and offers security type None.

## Decisions

- Defaults live in `SettingsManager::setDefaults`, not in an installer-written INI. An existing INI without explicit keys gets the new values on upgrade (it listens on loopback only, has no file transfer, blanks on connect). The user accepted this. An install that got a random password from an older setup keeps it, so it still asks for it.
- `AuthRequired=0` is the switch that makes an empty password usable: `CheckEmptyPasswd` rejects passwordless servers only when it is set, and `AuthenticateClient` / `AuthenticateLegacyClient` already offer `rfbNoAuth` for an empty password and `rfbVncAuth` for a set one. The empty-password warnings in the Properties dialog are gated by `AuthRequired` and stay quiet.
- `BlankOnConnect` takes effect only with `BlankMonitorEnabled=1`. `BlankInputsOnly` still applies (connect then blocks input only). With `BlankOnConnect=0` behaviour is as today: a viewer can still request a blank with `rfbSetServerInput`. INI-only setting, no Properties dialog checkbox.
- Blank ownership stays per client with the native `BlockInput`, as for the toolbar blank. No hand-over: when the owner disconnects the screen unblanks, even with other viewers still connected. A second full-control viewer cannot inject input while the owner holds the native block (existing limitation). A server-level blank with hook-only input blocking and a per-client hand-over were both considered and rejected by the user.
- View-only viewers do not blank (`m_keyboardenabled` false).
- Fixed port 5900 so the NetXMS agent always knows where to connect. When 5900 is busy the server does not listen, instead of moving to 5901+.
- `IdleInputTimeout=300`: the server only sends it to the viewer (`rfbIdleInputTimeout`); a viewer that honours it disconnects after 5 minutes without input, which also ends a forgotten blank. Viewers that ignore it are not limited.
- These defaults come from the configuration the user validated on a test system.
- Firewall rule in setup stays: harmless with loopback, needed when an admin turns `LoopbackOnly` off.
- `-setpasswd` keeps rejecting an argument that starts with `-`: without that, the documented `-setpasswd -random` would silently set the known password `-random`.
- A failed password write in setup fails closed: the service is not installed or started, and setup exits non-zero. On an upgrade the old service's registration (automatic start) points at the replaced exe, so `PrepareToInstall` disables it before files are replaced and only a successful password write sets it back to automatic. Accepted: a server that may be running without the password the admin asked for is worse than a stopped one.
- No installer is built from a commit between Task 1 and Task 5: the old setup's unchecked password write would, after Task 1, leave a passwordless server on failure. Tasks stay separate commits for review.
- Out of scope: what happens to a transfer already running when an admin turns file transfer off in Properties. This plan does not change it; Task 2 changes only what is refused while the setting is off.
- Not taken from review: sequencing an overlay's show after the previous overlay's close is processed. Two black full-screen windows for the moment between a posted `WM_CLOSE` and its handling look the same as one; the plan guarantees only that the old one does close.

### Facts found in discovery and review

- `vncDesktop::SetBlockInputState(true)` called while already blocked turns the blank *off* (it toggles when `blankmonitorstate == newstate == 1`). Two viewers connecting at the same time can both see "not blocked" and both call it.
- The blank side effects must not run under a lock that the desktop thread also takes: on the monitor-power branch `SetBlankMonitor` does `SendMessage` to the desktop window, and the desktop thread calls `SetBlockInputState(false)` when the last client goes (`vncdesktopthread.cpp`). So the new lock protects only an ownership token; acquire takes the token, then applies effects; release removes effects (native block first, on the owner's thread), then returns the token.
- The non-owner `status=0` branch in the `rfbSetServerInput` handler calls `SetBlockInputState(false)` when the desktop is already unblocked. It is redundant and can clear a blank another client just acquired.
- `SetBlockInputState(false)` reads the current `BlankMonitorEnabled` / `BlankInputsOnly` to decide what to undo. If an admin changes them while a blank is active, the overlay stays. Release must undo what was applied (`blankmonitorstate`), not what the settings say now.
- Native `BlockInput` is bound to the calling thread; `UpdateNativeInputBlock` in the client loop applies it on the owner's thread after each input-desktop check. The blank-on-connect trigger must run there, before that call, not in the SetEncodings-dependent `need_first_keepalive` branch.
- The client loop already records the current `rfbServerRemoteInputsState` at loop start, but sends queued state only when `m_Support_rfbSetServerInput` is set, which happens only after the viewer itself sends `rfbSetServerInput`. `SendServerStateUpdate` already checks `m_wants_ServerStateUpdates`. The queued `m_state`/`m_value`/`m_want_update_state` are written by other threads without a lock, and the receive loop sends them without the update lock while the update thread may be writing framebuffer data.
- `LayeredWindows::create_black_window` shows the window itself, and "off" finds the window with `FindWindow`, which can hit a previous overlay still closing. The start/stop race applies only to the layered-window branch (Win10 19041+); older Win10 (LTSC 2016/2019) uses `SC_MONITORPOWER`.
- `AuthenticateClient` (RFB ≥ 3.7) always sends SecurityResult. RFB 3.7 sends it only for VNC auth, not for None (RFC 6143 appendix A.2). `AuthenticateLegacyClient` (3.3) already omits it.
- With file transfer disabled, `rfbFileTransfer` still runs user impersonation (and, from the service, disconnects the viewer when impersonation fails), accepts `rfbFileTransferSessionStart` (which stops clipboard sending), and `rfbFileHeader` allocates buffers and calls `SendFileChunk` with no upload open. File transfer can also be turned off at runtime in the Properties dialog.
- Setup: `[Run]` entries cannot be checked. `AfterInstall:` on a `[Files]` entry runs during file copy, before `[Run]`; Inno catches exceptions in it, so `Abort` there does not stop setup. The bundled `nxvnc.ini` has `onlyifdoesntexist` and comes after `nxvnc.exe` in `[Files]`; `RunSetPasswd` creates the INI, so a hook on the exe entry would make setup skip the site INI. `RunHidden` logs the full command line on failure.
- `SettingsManager::load` does not apply the `setLoopbackOnly` rule (`LoopbackOnly` forces `AllowLoopback`): a site INI with `AllowLoopback=0` and no `LoopbackOnly` would listen on loopback and reject every loopback peer.

## Verification

No host-testable unit covers these paths (`make test` covers only `CaptureGeometry.h`). Each task is gated by `make -j8 server` building without new warnings; Task 5 also by `make installer` on Windows. Manual Windows cases are listed under Post-Completion.

## Tandem

| Task | Writer | Reviewer |
|---|---|---|
| 1 | codex | claude |
| 2 | codex | claude |
| 3 | claude | codex |
| 4 | claude | codex |
| 5 | codex | claude |

## Implementation Steps

### Task 1: Passwordless loopback defaults

Server: settings, RFB handshake.

- [x] `setDefaults`: `LoopbackOnly=1`, `AuthRequired=0`, `AutoPortSelect=FALSE` (port stays `RFB_PORT_OFFSET`), `IdleInputTimeout=300`
- [x] `load`: `LoopbackOnly` forces `AllowLoopback`, as `setLoopbackOnly` does
- [x] `AuthenticateClient`: no SecurityResult for RFB 3.7 with `rfbNoAuth`; 3.7 with VNC auth and all of 3.8 unchanged
- [x] `make -j8 server` passes

### Task 2: File transfer off by default

Server: settings, `rfbFileTransfer` handling.

Keep message framing: the message body is still read; only the side effects are skipped and operations get the normal denial.

- [x] `setDefaults`: `EnableFileTransfer=FALSE`
- [x] With file transfer disabled: no user impersonation and no external-service disconnect guard; `rfbFileTransferSessionStart` ignored, `rfbFileTransferSessionEnd` still clears the session flag; `rfbFileHeader` does nothing unless a source file is open (the running flag is first set inside the header handler, so it cannot be the guard)
- [x] `make -j8 server` passes

### Task 3: Black window start/stop race

Server: `LayeredWindows` (layered-window branch only).

The worker creates the window hidden, then under a lock checks that its start was not cancelled, records its HWND and shows it. "Off" cancels a pending start and closes the recorded HWND, not whatever `FindWindow` returns. Worker state outlives the `LayeredWindows` caller or the worker is joined before it is freed.

- [x] Off before the window exists leaves no black window; on/off/on ends with exactly one
- [x] The class-name `FindWindow` close in `vncDesktopThread::run_undetached` teardown goes through the same cancel/close path
- [x] Delete `docs/backlog/blank-window-start-stop-race.md`
- [x] `make -j8 server` passes
- ⚠️ The worker records the HWND under the lock but shows the window after releasing it: `SW_SHOWNORMAL` activates the window and can wait on another thread that may be blocked on the lock in `CloseBlackWindow`. An "off" between the record and the show posts `WM_CLOSE`, which the worker's message loop handles, so the window can appear only for that moment. The logo loads while the window is still hidden, before the cancel check, so nothing slow runs between the show and the loop.
- ➕ A worker that records its window closes a window recorded before it: before Task 4 two viewers can both start a blank.
- ➕ The monitor-power branch's "just in case" class-name close also uses `CloseBlackWindow`. Worker state is file-scope, so it outlives the `LayeredWindows` instance.

### Task 4: Blank on connect

Server: settings, `vncDesktop`, client loop. Docs: README.

`vncDesktop::TryAcquireBlock()` / release: a mutex guards only the ownership token, never the blank side effects (see Facts). Acquire takes the token then applies the blank; release removes the native block on the owner's thread, then the visual blank as it was applied, then returns the token.

- [x] `BlankOnConnect` in `SettingsManager`: default 1, load/save in `[admin]` next to `BlankMonitorEnabled`; README line for the key
- [x] One-shot in the client loop after successful input-desktop selection, before `UpdateNativeInputBlock`: when `BlankOnConnect && BlankMonitorEnabled && m_keyboardenabled` and `TryAcquireBlock()` succeeds, the client becomes owner
- [x] `rfbSetServerInput`: status=1 uses `TryAcquireBlock()`; owner status=0 and disconnect cleanup use the token release; the redundant non-owner status=0 branch is removed
- [x] `SetBlockInputState(false)` undoes the applied visual blank regardless of the current `BlankMonitorEnabled` / `BlankInputsOnly`
- [x] Desktop-thread teardown: under the token mutex, close acquisition before `KillAuthClients`. If a client holds the token, its own cleanup releases the native and visual blank (the native release only works on the owner's thread); the desktop-side forced release runs only when the token is free. Teardown never waits for a client thread
- [x] Server-state send: gate on `m_wants_ServerStateUpdates` instead of `m_Support_rfbSetServerInput`; the pending flag is atomic and the send samples the current desktop input state; the packet is sent under the client's update lock
- [x] `make -j8 server` passes
- ➕ The pending server-state flag now carries only the remote-inputs state, which is the only state queued, so `m_state`/`m_value` and `m_Support_rfbSetServerInput` are gone and the send reads `InputBlockRequested()`. The flag stays pending until the viewer asks for ServerState updates in SetEncodings, so a blank on connect that comes before SetEncodings still reaches the viewer.
- ➕ Every client exit goes through the common cleanup that releases the block: the GII-disabled disconnect returned from the client thread before it. The display-restart failure paths no longer kill clients before the teardown closes acquisition. Release needs status=0 and ownership only, so an owner whose keyboard was disabled can still release.

### Task 5: No random password in setup and `-setpasswd`

Server CLI, installer, docs.

- [x] `RunSetPasswd`: remove random generation; empty argument or one starting with `-` is an error (exit 1). Update usage in `winvnc.h` and the `PasswordTool.h` comment
- [x] `nxvnc.iss`: `nxvnc.exe` becomes the last `[Files]` entry; its `AfterInstall` runs `-setpasswd` only for a non-empty `/setpasswd`, with `Exec` directly (no command line in the log). With a non-empty `/setpasswd` and an existing service, `PrepareToInstall` also sets that service to disabled (checked; a failure is a preparation error, before any file is replaced). On write failure: error message, service `[Run]` entries skipped via `Check:`, non-zero exit code (`GetCustomSetupExitCode`); the service stays disabled. On success an existing service is set back to automatic (checked) before `-install`: `-install` does not change an existing service's start type and cannot start a disabled one. A fresh install has no service to reconfigure; `install_service` creates it as automatic
- [x] `nxvnc.iss`: `IsValidPassword` accepts empty, still rejects a leading `-`; error text and header comment say "no password when not set"
- [x] `extractConfig`: the non-admin message for a missing shared INI no longer says an administrator must run nxvnc first
- [x] `README.md`: unattended install text (no generated password, new run order), the clean-install defaults with the keys to change them; Configuration item 3 no longer says setup always creates the INI
- [x] `docs/backlog/installer-unchecked-run-steps.md`: drop the `-setpasswd` part, keep what is left
- [x] `make -j8 server` passes without new warnings
- [ ] `make installer` builds on Windows
  - The macOS host lacks MSYS2 `cygpath` and Inno Setup's Windows compiler. The installer build and manual Windows cases are pending.
- ➕ From Claude's review: `PrepareToInstall` stops the service before it disables it, so a failed stop aborts setup with the start type unchanged. The `sc config ... start= auto` entry runs before `-install`, so a no-password re-run after a failed password write starts the service at once.

## Post-Completion

Manual verification on Windows (fresh VM, no prior `%ProgramData%\NetXMS\VNC Server`). Viewers: UltraVNC viewer and the NetXMS console viewer, plus a 3.7-only client for the handshake cases.

1. Install without `/setpasswd`: no password records in the INI; `netstat -ano` shows 5900 only on 127.0.0.1 (and ::1 with IPv6); with 5900 held by another program, the server does not move to 5901; the UltraVNC viewer shows the 300 s idle timeout and disconnects after it; a loopback viewer connects with no auth using RFB 3.3, 3.7 and 3.8.
2. Same viewers: the screen blanks on connect, local keyboard and mouse are blocked, also after Ctrl+Alt+Del (with the viewer idle, then after it sends input); the viewer's input button shows "blocked" without being pressed; disconnect unblanks and local input works. Also with a viewer that does not negotiate ServerState.
3. `BlankInputsOnly=1`: connect blocks local input, no black window. `BlankMonitorEnabled=0`: no blank on connect. Change either in Properties while a blank is active, then disconnect: nothing stays blanked or blocked.
4. File transfer disabled: refused without disconnect; clipboard still works in the same session. `FileTransferEnabled=1`: upload and download work.
5. Connect and disconnect immediately, repeated; also with a temporary `Sleep` in `BlackWindow` before window creation, and on/off/on with the toolbar: no black window after the final off; after on/off/on exactly one once the old window's close is handled.
6. Server-enforced view-only (distinct view-only password, or remote inputs disabled): no blank on connect.
7. `BlankOnConnect=0`: no blank on connect; the toolbar button still blanks and unblanks.
8. Two full-control viewers: A blanks; B connects, nothing changes; A leaves, the screen unblanks. Two viewers connecting at the same moment: the screen ends up blanked. Restart the service while a viewer holds the blank: no black window or input block remains.
9. Install with `/setpasswd=secret` and a bundled `nxvnc.ini` with `[admin]` keys and `Secure=1`: site settings kept, the viewer is asked for the password (RFB 3.7 and 3.8). With the password write forced to fail: setup reports failure with a non-zero exit code (interactive and `/VERYSILENT`), the service is not installed or running, and the password-write diagnostics in the log have no password (Inno's own `/LOG` header can still contain the setup command line; the existing exposure note in `nxvnc.iss` stays). Same failure as an upgrade over an automatic service, then reboot: the service stays stopped (disabled); a successful re-run enables and starts it at once, and a viewer connects with the password.
10. Upgrade over an install that has a random password from an older setup: the password still works.
11. Windows 10 LTSC 2019 VM (monitor-power branch): blank on connect switches the monitor off, disconnect brings it back.
