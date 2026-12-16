# Repo cleanup: server-only fork

## Overview

The fork (raden) ships only the server. `make` builds `winvnc.exe`, `setpasswd.exe` and `setcad.exe` with mingw-w64, and `installer/UltraVNC_raden_x64.iss` installs them. The repo still holds the upstream viewer, the repeater, add-ons that nothing builds, five other build systems, the SingleClick (SC_20) variant, and server features that are not shipped or not wanted.

This plan removes them in two phases:
- Phase 1 (Tasks 1–4) deletes code that is not built. The `.o` files and resources must stay the same.
- Phase 2 (Tasks 5–11 and 13) removes server features, one feature for each task.

"Each task is green" means that the Makefile build, `make test` and the raden installer work after each task. The deleted upstream build systems (cmake, the upstream `.iss` files) can be broken between Task 1 and Task 2.

## Decisions

- **Server only.** `vncviewer/` and `repeater/` go, together with everything that only they use.
- **Removed features:**
  - the UDP echo server
  - `logging.dll` event logging
  - AVILOG
  - the Windows 8 keyboard helper
  - MS-Logon
  - the HTTP/HTTPS server with noVNC and SchannelTLS
  - the DSM plugin loader
- **Kept:** all encoders (including Ultra/lzo and XZ/liblzma), `setpasswd`, `setcad`, `make test`, and the `-sc_exit`/`-sc_prompt` command-line options. These options work without SC_20.
- **libsodium stays.** `SettingsManager` uses it for the hash of the Properties admin password: `sodium_init`, `crypto_pwhash_str` and `crypto_pwhash_str_verify`.
- **Out of scope:** text chat, file transfer and the session list. They may be removed later, after a separate decision.
- **One commit for each task, directly on main.** No branch. You can revert or bisect each removal alone.
- **`tests/clipboard.cpp` stays.** It tests the extended-clipboard wire format in `common/Clipboard`, which the server uses (regression test for `3842e343`). It needs `windows.h`, so it gets a mingw target `make clipboard-test` for a manual run on Windows, in place of its `.vcxproj`.
- **MS-Logon upgrade: documentation only.** An ini with MS-Logon on is now read as plain VNC auth. With `AuthRequired=0` and no VNC password, the server then offers `rfbNoAuth`. MS-Logon never worked on raden, because none of its backend DLLs were shipped. The commit message and the README tell MS-Logon users to set a VNC password and `AuthRequired=1` before they upgrade. There is no code guard.
- **Send errors are reported after Task 11.** The DSM send functions with a `msgType` argument (`SendExact`/`SendExactQueue`, IPv4 and IPv6) ignore the result of the inner send and always return `VTrue`. Task 11 merges them into the plain functions, so callers see real send failures and drop dead clients sooner. The user chose this behaviour change. The commit message says so.
- **HTTP (Task 9) goes before MS-Logon (Task 10).** `vnchttpconnect.cpp` reads `getRequireMSLogon()`, so this order keeps each task green without an extra edit.
- **Plugin streaming message: deleted outright, not drained.** A viewer that sends `rfbNotifyPluginStreaming` has a DSM plugin turned on, and it cannot talk to a server that has no plugin anyway.
- **One Windows smoke test, after Task 11.** If it fails, bisect over Tasks 5–11.
- **Ruled out:**
  - Two large commits: the feature diff would mix six features in `vncclient` and `PropertiesDialog`.
  - A branch with a squash: it goes against the commit-on-main rule and loses the per-feature reverts.
  - Draining the streaming message for compatibility (see above).

## Non-obvious facts from discovery

- **SC_20** is the upstream SingleClick product: a one-time reverse-connect exe with no auth, an embedded SecureVNC plugin and changes to UAC consent. Only the `SC_20` configurations of `winvnc.vcxproj` defined it, and commit `d2dc81c7` deleted that file. `make` compiles `ScSelect.cpp`, but the whole file is inside `#ifdef SC_20`, so the object is empty.
- **SC_20 forms that a simple unwrap gets wrong:**
  - `#if defined(SC_20)` in `winvnc.rc` and `resource.h`.
  - `#else` branches that hold the real defaults, for example `ReverseAuthRequired=true` in `SettingsManager::setDefaults`.
  - `_VIEWER`/`UNICODE` blocks nested in the non-SC branch of `CDSMPlugin::LoadPlugin`.
  - `ScSelect.h` is included without a guard in `winvnc.cpp`, `vncserver.cpp` and `vncmenu.cpp`.
- **`common/win32_helpers.cpp`** includes `../vncviewer/res/resource.h` under `#ifdef _VIEWER`. Unwrap it before you delete the viewer.
- **`buildtime.cpp`** uses `__DATE__`/`__TIME__` and is rebuilt on every link. `ScopeGuard.h` uses `__LINE__` only for local names, and only `credentials.cpp` uses it. That file is not touched.
- **The keyboard helper** works only on Windows 8/8.1. `VNC_OSVersion` clears `OS_WIN8` on major version 10, and every helper entry point returns, or falls through to `keybd_event`, when `!OS_WIN8`.
- **The desktop sink uses the keyboard helper:** `extern g_lockcode` (defined in `uvncUiAccess.cpp`), the writes in `ShutdownInitWindowthread`/`StopInitWindowthread`, the `g_lockcode` wait at the end of the sink window thread, and timer 1001. That timer exists only to call `keepalive()`.
- **`logging.dll` is loaded in seven places:** four in `vncclient.cpp` (connect, disconnect, failed logon, info) and three in `CheckUserGroupPasswordUni2` in `vncntlm.cpp` (failure, full access, view-only).
- **MS-Logon is more than the auth types.** The "Configure MS-Logon groups" button opens `IDD_MSLOGON` through `vncsetauth.*` (`PropertiesDialog::m_vncauth`), with the settings `Group1-3`/`locdom1-3` in ini section `admin_auth`. `-securityeditor` loads `authSSP.dll`, and `-securityeditorhelper` goes through `serviceHelpers::winvncSecurityEditorHelper_as_admin`. `SettingsManager::logfile` (`mslogon.log`, set up in `winvnc.cpp`) has only one reader: `vncntlm.cpp`. The ini key is `MSLogonRequired`.
- **The auth list does more than MS-Logon.** `AuthenticateClient` first sends the `rfbUltraVNC` marker and `rfbClientInitExtraMsgSupportNew`. `vncServer::TextChatClient` and the viewer's file transfer depend on the Continue result of the marker. `m_ms_logon` also controls the SecureVNC plugin auth paths and `AuthenticateLegacyClient`. `rfb/dh.*` is used only by MS-Logon functions. `RequireMSLogonIII` is a separate ini key.
- **HTTP also runs on the RFB listener.**
  - `vncSockConnectThread::run_undetached` calls `vncHTTPClaimBridgedPeer` on each accept.
  - It calls `maybeHandleHTTPRequest` when the HTTP port and the RFB port are the same.
  - The bridged-peer override also affects `vncClientThread::CheckLoopBack` and `InitSocket`.
  - Only HTTP uses the TLS callbacks in `vsocket`: `HTTPWorkerThread`, `SendExactHTTP` and `ReadExactHTTP`. RFB sockets have no TLS path.
  - The bridge also adds `VSocket::SetForwardedPeerName`/`IsForwarded`/`m_forwardedPeer`, the forwarded branch in `GetPeerName`, `CreateBindLoopback4` and `GetSockPort`.
  - `PropertiesDialog::onTabsAPPLY` saves the RFB port only when `IDC_PORTHTTP` exists and parses. `DlgInitDialog` and `InitPortSettings` enable the RFB field from the relation between the two ports.
- **The raden firewall rule** allows all TCP ports for `winvnc.exe`. Today HTTP port 5800 is open on every install. UDP is not allowed, so the echo server was reachable only with the firewall off.
- **DSM in the no-plugin byte path.**
  - Plugin transformation happens only when both the plugin-use check and the enabled check are true.
  - The plain paths are:
    - the message type read with offset 1 in `vncClientThread::run`;
    - `vncClient::SendRectangle`, which queues the bytes that `EncodeRect` returns (Tight and other encoders also queue from inside the encode call);
    - `Send` and `SendQueued`, the zero-length send, and the partial-read loop for both address families in `vsocket.cpp`.
  - `vncClientThread::run` sends `NotifyPluginStreamingSupport` for the pseudo-encoding even when no plugin is loaded.
  - `TextChat::TextChatDlgProc` shows `IDS_WARNING` only when DSM is off.
  - `vncEncodeUltra::EncodeOneRect` reads `m_pIntegratedPluginInterface` and turns Ultra queueing off without a plugin. With a plugin, `InitSocket` turns queueing off too, so Ultra queueing is off in every case today. `InitSocket` is the only writer of `vncEncodeMgr::m_fEnableQueuing`, which the constructor leaves uninitialized and `SetEncoding` reads when it selects Ultra. This is separate from the `m_use_queue`/`AvailableQueueEnabled` negotiation.
  - `vsocket.h` gets `<winsock2.h>`, `<windows.h>` and `omnithread.h` only through `DSMPlugin.h`.
- **The `IDC_VIDEO` block in the Properties init also fills `IDC_EDIT_PATH`** with the log path. Without that, Apply writes an empty `path=`. It also hides the "CLEAR AVI ENCODER" button (`IDC_CLEAR`).

## Verification

**Phase 1 (Tasks 1–4): object identity.**
1. Build the parent commit and the task commit into separate directories, `make BUILD=build/a` and `make BUILD=build/b`, with the same `SOURCE_DATE_EPOCH`.
2. The sets of relative paths under both `$(BUILD)/obj` must be the same, so a missing or extra object fails. `cmp` every `.o`, including the `setpasswd` and `setcad` objects and their resource objects.
3. Convert both `winvnc.rc.o` files with `windres -J coff -O res`, and compare the resource records by type, ID and language.

The only differences allowed are named in each task. A `windres` `.rc` text diff only helps to explain a difference. Identical objects do not check the link step, so also read the three link recipes when the Makefile changes, and run `make test`.

**Phase 2 (Tasks 5–11, 13):**
- `make` and `make test` pass.
- `git grep` finds no reference left to the removed feature: symbols, ini keys, control IDs, strings, file names. A deleted source file also leaves `SERVER_SRC`.
- When a control is removed, the controls below it in the same dialog move up, so that no gap stays. A group box or label that is left with no controls goes too.
- Old ini files can still have the removed keys. Nothing reads them.
- Each commit message says what disappears for the user.

Runtime behaviour on Windows is checked once, in Task 12.

## Implementation Steps

### Task 1: Remove vncviewer and repeater

Build, shared code (`common/`), tests.

- [x] `vncviewer/`, `repeater/`, `translations/vncviewer/` and `common/mnemonic.*`/`mn_wordlist.c` are deleted
- [x] `#ifdef _VIEWER` in `common/win32_helpers.cpp` is resolved to the server branch. The `_VIEWER` blocks in `DSMPlugin.cpp` stay until Task 11
- [x] `tests/*_regression.py` are deleted. They are MSBuild scripts for viewer files
- [x] Phase 1 check: all objects and resources are the same

### Task 2: Remove the old build systems, add `make clipboard-test`

Build.

- [x] these are deleted:
  - `cmake/`, `vcpkg.json`, `vcpkg-configuration.json`, `vcpkg.json.license`, `triplets/`, `qt/`
  - every `*.sln`, `*.vcxproj*`, `*.vcproj`, `*.pro`, `*.dsp`, `*.dsw` and `Directory.Build.props`
  - `rdr/Makefile.bcc32`, `rdr/Makefile.in`, `rfb/Makefile.in`, `omnithread/build-bcc32.bat`
  - the upstream `installer/UltraVNC_installer_x64.iss` and `x86.iss`
  - `winvnc/UltraVnc/*.vdproj`, `winvnc/building.txt`, `winvnc/winvnc/cpp.hint`
- [x] `make clipboard-test` builds `tests/clipboard.exe` with mingw from `tests/clipboard.cpp`, `common/Clipboard.cpp`, `rdr/ZlibInStream.cxx` and `rdr/ZlibOutStream.cxx`, with `-D_VCPKG`, the deps stamp as a prerequisite (it provides `zlib.h` and `zstd.h`), and static zlib. `make` and `make test` do not build or run it. The target is run once in this task
- [x] Phase 1 check: all objects and resources are the same

### Task 3: Remove files that nothing builds

Server sources, add-ons, data.

- [x] these are deleted:
  - `avilog/`, `DSMPlugin/MSRC4Plugin`, `DSMPlugin/TestPlugin`, `uvnc_settings/`, `translations/`
  - `winvnc/createpassword`, `CloudDialog.*`, `Timer.cpp`, `service.cpp`, `vnclogon.cpp`
  - `rfb/vncauth.*`, `omnithread/threaddata.cpp`, `winvnc/history.txt`
  - headers with no users: `vnclogon.h`, `common/VersionHelpers.h`, `rfb/zrleDecode.h`, `rfb/xzDecode.h`
- [x] orphan resources are deleted: `IDD_DIALOGCLOUD` with its `AFX_DIALOG_LAYOUT` and `DESIGNINFO` entries and its `IDC_CLOUD*`/`IDC_CHECKCLOUD`/`IDC_STARTCLOUD`/`IDC_EXTERNALIPADDRESS`/LED control IDs (only `CloudDialog.cpp` used them), the LED bitmaps `IDB_RED`/`IDB_GREEN`/`IDB_YELLOW`, and the unused `IDB_COLLAPS`/`IDB_EXPAND`, with their bitmap files in `res/`
- [x] `vncdesktop.h` still includes `avilog/avilog/AVIGenerator.h`, but only under `#ifdef AVILOG`. Task 7 removes that block
- [x] Phase 1 check: all objects are the same. The resources are the same except these deleted records: `RT_DIALOG` and `AFX_DIALOG_LAYOUT` 127 (`IDD_DIALOGCLOUD`), and the `RT_BITMAP` records of the five bitmaps

### Task 4: Remove SC_20

Server (settings, startup, tray menu, client auth), resources, build.

- [x] SC_20 is removed with `unifdef -USC_20` on the files that contain it, and the diff is reviewed for the forms listed in "Non-obvious facts". `#ifndef SC_20` code stays, without its guards
- [x] `ScSelect.*` and its unguarded includes are removed, and `ScSelect.cpp` is out of `SERVER_SRC`
- [x] `winvnc/loadmemory/`, `SC_20/helpdesk.txt`, `res/SecureVNCPlugin.dsm`, the `IDR_TRAYMENU1` menu and the `IDC_TITLEWINDOW` dialog (only `ScSelect.cpp` used it) with its `AFX_DIALOG_LAYOUT` and `DESIGNINFO` entries are deleted
- [x] Phase 1 check: all objects are the same except the empty `ScSelect.o`, which is gone. The resources are the same except `RT_MENU` 109 and `RT_DIALOG`/`AFX_DIALOG_LAYOUT` 1208 (`IDC_TITLEWINDOW`), which are gone
- ➕ the control IDs that only `IDC_TITLEWINDOW` used (`IDC_LIST`, `IDC_TEXTTOP`/`MIDDLE`/`BOTTOM`/`RIGHTBOTTOM`, `IDC_HELPWEB`, `IDC_CLOSE`, `IDC_CONNECT`, `IDC_LOGO`, `IDC_SCEXPAND`, `IDC_STATICIDCODE`) are deleted from `resource.h`, as Task 3 did for the Cloud dialog. `IDC_IDCODE` stays: `vncconndialog.cpp` uses it

### Task 5: Remove the UDP echo server

Server (listener).

- [x] `UdpEchoServer.*`, its include and the `StartEchoServer` call in `vncsockconnect.cpp`, and its `SERVER_SRC` entry are removed. Nothing listens on UDP

### Task 6: Remove logging.dll event logging

Server (client auth, MS-Logon checks), add-ons.

- [x] all seven `logging.dll` loads are removed, in `vncclient.cpp` and `vncntlm.cpp`
- [x] the `vnclog.Print` failure message in `vncClientThread::LogAuthResult`, the permission check next to the info log in `InitAuthenticate`, and the DLL cleanup in `vncntlm.cpp` stay
- [x] `addon/eventMessageLogger/` and `addon/ms-logon/logging/` are deleted
- [x] code that only fed the DLL goes: the `isconnected` parameter of `LogAuthResult`, the `connected` parameter of `AuthenticateClient`, and `vncClient::GetClientDomainUsername`
- ⚠️ `AuthenticateLegacyClient(bool isconnected)` was already ignoring its parameter before this task (the only caller passes `true`, the body never reads it). It stays; Task 10 rewrites that function

### Task 7: Remove AVILOG

Server (desktop capture, settings, Properties).

- [x] the `#ifdef AVILOG` blocks are deleted with their contents in `vncdesktop.h`, `vncdesktop.cpp` and `vncdesktopthread.cpp` (`AviGen->AddFrame`)
- [x] the `Avilog` setting, `vnclog.SetVideo`/`GetVideo` with their calls in `winvnc.cpp` and `PropertiesDialog.cpp`, the "Log to video" control `IDC_VIDEO` with its click handler, and the `IDC_CLEAR` button with its handler and `VNCLog::ClearAviConfig` are removed
- [x] the Properties init still fills `IDC_EDIT_PATH` with the log path, and `IDC_EDIT_LOG` moves up on `IDD_FORM_Log`

### Task 8: Remove the Windows 8 keyboard helper

Server (key injection, desktop sink, settings, Properties).

- [x] every `keybd_uni_event` call becomes `keybd_event`. Today Windows 10 and 11 already take this path
- [x] `uvncUiAccess.*` with its `SERVER_SRC` entry and its includes (`vncclient.cpp`, `vncdesktopthread.cpp`, `vnckeymap.cpp`, `vncdesktopsink.cpp`), and the `Shellexecuteforuiaccess` declaration in `winvnc.cpp`, are removed
- [x] in `vncdesktopsink.cpp`, the `keybd_initialize`/`keybd_delete` calls, `g_lockcode` (extern, writes and wait) and timer 1001 (`SetTimer`, `KillTimer` and the `WM_TIMER` branch) are removed. The sink thread shutdown and the cursor timer stay
- [x] `EnableWin8Helper`, `IDC_WIN8_HELPER` and `uvnckeyboardhelper/` are removed

### Task 9: Remove the HTTP server, noVNC and SchannelTLS

Server (listener, sockets, server object, settings, Properties), resources, build, submodule.

- [x] the HTTP dispatch on the RFB listener (`vncHTTPClaimBridgedPeer`, `maybeHandleHTTPRequest`) is removed, with the bridge parts of `VSocket` (`SetForwardedPeerName`, `IsForwarded`, `m_forwardedPeer`, the forwarded branch in `GetPeerName`, `CreateBindLoopback4`, `GetSockPort`) and their checks in `CheckLoopBack` and `InitSocket`
- [x] `vnchttpconnect.*` and `SchannelTLS.*` with their `SERVER_SRC` entries, the `TLSCallbacks` hooks and `SendExactHTTP`/`ReadExactHTTP` in `vsocket`, `m_httpConn`/`m_httpsConn`, `vncMenu::port_http`, the `-httpproxy` constant and `HTTP_PORT_OFFSET`/`DISPLAY_TO_HPORT`/`HPORT_TO_DISPLAY` are removed
- [x] `vncServer::SetPorts` takes only the RFB port. In Properties, the Auto/Manual choice and the RFB value alone control the RFB field and its save in `onTabsAPPLY`, `DlgInitDialog` and `InitPortSettings`
- [x] `EnableHTTPConnect`, `HTTPPortNumber`, `TLSPort`, `TLSCertThumbprint`, the other TLS settings and their controls (`IDC_CONNECT_HTTP`, `IDC_STATIC_HTTPPORT`, `IDC_PORTHTTP`, `IDC_PORTHTTPS`, `IDC_TLS`) are removed
- [x] `res/webviewer_index.html`, the `IDR_WEBVIEWER_*` resources, `3rdparty/`, `.gitmodules` and the `NOVNC` Makefile rule are removed
- ➕ `vncServer::SetPorts` is renamed `SetPort`, since it takes one port. `VSocket::ConnectLoopback4` and `GetPeerPort` go too: only the bridge used them
- ➕ `DlgInitDialog` now checks the Auto radio from `AutoPortSelect`, as `InitPortSettings` does. Before, it only set Manual (and only when the ports were not a standard display pair), so on open with Auto on neither radio was checked, and OK saved `AutoPortSelect=0`
- ➕ the Incoming tab rows below the removed HTTP row move up 13 units, and the group box shrinks by the same amount

### Task 10: Remove MS-Logon

Server (auth negotiation in `vncclient`, settings, Properties), shared `rfb/`, add-ons.

This task keeps all auth that is not MS-Logon:
- the `rfbUltraVNC` marker with its Continue result
- `rfbClientInitExtraMsgSupportNew`
- SCPrompt with its continuation
- the SecureVNC plugin auth, until Task 11
- the current `rfbVncAuth`/`rfbNoAuth` choice, in both `AuthenticateClient` and `AuthenticateLegacyClient`

`m_ms_logon` is removed, and every site takes its current false branch.

- [x] the MS-Logon IV and III auth, the MS-Logon II reject handshake and the dead `SessionSelect` pseudo-auth are removed
- [x] `m_ms_logon` is gone from `AuthenticateClient`, `AuthenticateLegacyClient`, `AuthSecureVNCPlugin` and `AuthSecureVNCPlugin_old`, and the plugin handshake completion is kept
- [x] `vncntlm.cpp`, `rfb/dh.*` and `vncsetauth.*` with their `SERVER_SRC` entries, `PropertiesDialog::m_vncauth`, and the rest of `addon/` are removed
- [x] the settings `MSLogonRequired`, `NewMSLogon`, `RequireMSLogonIII`, `Group1-3`/`locdom1-3` (`admin_auth`) and `SettingsManager::logfile` with the `mslogon.log` setup in `winvnc.cpp` are removed
- [x] `-securityeditor`, `-securityeditorhelper`, `serviceHelpers::winvncSecurityEditorHelper_as_admin`, the `ID_UNABLE_PROC_MSLOGON` string and the MS-Logon missing-DLL strings in `Localization.h` are removed
- [x] `vncClient::m_client_domain_username` with its allocation in the MS-Logon routines and its handling in the constructor and destructor, and the `rfbLegacy_MsLogon`/`rfbUltraVNC_MsLogon*` identifiers in `rfb/rfbproto.h`, are removed
- [x] the `IDD_MSLOGON` dialog with its IDs and layout entries, the three MS-Logon controls (`IDC_MSLOGON_CHECKD`, `IDC_NEW_MSLOGON`, `IDC_MSLOGON`), and the "Windows authentication" group box and "Admin account required" label on `IDD_FORM_AUTHENTICATION` are removed
- [x] the commit message holds the upgrade note for MS-Logon users
- ➕ `ID_AUTH_NOT_FO` and `ID_AUTHAD_NOT_FO` ("You selected MS-Logon, but the auth.dll / authad.dll was not found") go with the other MS-Logon DLL strings. `AuthenticateLegacyClient` loses its unused `isconnected` parameter (the ⚠️ from Task 6), `replaceFilename` in `winvnc.cpp` goes (its only use was `mslogon.log`), and `UltraVNCService.h` now includes `common/inifile.h` itself; it used to get it through `vncsetauth.h`
- ➕ the Authentication tab rows below the removed "Windows authentication" box move up 48 units
- ⚠️ the RFB version-numbering comment in `rfb/rfbproto.h` (lines ~163-245) still mentions MS-Logon: it documents how old viewers and servers encoded features in the minor version, which still holds for the protocol, so it stays

### Task 11: Remove the DSM plugin loader

Server (sockets, client thread, rectangle send, server object, settings, Properties, TextChat), build.

This is the highest-risk task. A wrong branch in `vsocket` corrupts the RFB stream. Read each removed `vsocket` branch against the plain paths in "Non-obvious facts".

- [x] the plugin buffering in `vsocket` send and receive, the DSM rectangle framing and `NetRectBuffer` are removed. The plain paths keep their current behaviour
- [x] the `msgType` send functions are merged into the plain ones, so callers see real send errors. The commit message says so
- [x] `vsocket.h` includes `<winsock2.h>`, `<windows.h>` and `omnithread.h` directly. Ultra queueing stays off: `vncEncodeMgr::m_fEnableQueuing`, `vncEncodeMgr::EnableQueuing` and the `SetEncoding` call that passes it to Ultra are removed, and `vncEncodeUltra::EncodeOneRect` sets `m_queueEnable = false` with no plugin check. `m_use_queue`/`AvailableQueueEnabled` stay
- [x] the SecureVNC plugin auth types, `NotifyPluginStreamingSupport` and the `rfbNotifyPluginStreaming` message case are removed
- [x] `TextChatDlgProc` shows `IDS_WARNING` always, without the plugin lookup
- [x] plugin loading in `vncserver`, `UseDSMPlugin`/`DSMPlugin`/`DSMPluginConfig`, the plugin controls (`IDC_PLUGIN_CHECK`, `IDC_PLUGINS_COMBO`, `IDC_PLUGIN_BUTTON`) with the "Encryption" group box, and `DSMPlugin/` with its `SERVER_SRC` entry are removed
- [x] dead DSM leftovers go: the strings `ID_PLUGIN_LOADIN`, `ID_PLUGIN_NOT_LOAD`, `ID_NO_PLUGIN_DETECT`, `rdr/FdInStream` `m_fDSMMode`/`SetDSMMode` with `SetReadFromMemoryBuffer`/`GetReadFromMemoryBuffer` and the saved rectangle buffer (only the viewer used them; the short-read delegation to `InStream::readBytes` and the socket branch stay), the `rfbUltraVNC_SecureVNCPlugin*`/`rfbLegacy_SecureVNCPlugin`/`rfbNotifyPluginStreaming`/`rfbEncodingPluginStreaming` definitions in `rfb/rfbproto.h`, and the sodium include in `vncclient.cpp` if nothing there uses it
- ➕ also gone because nothing else used them: `vncEncodeUltra::EnableQueuing`, the `rfbNotifyPluginStreamingMsg` struct and its `rfbServerToClientMsg` member, `VSocket`'s `m_TransMutex`/`m_RestMutex`/`m_CheckMutex`, the plugin-interface cleanup in the `Close*` functions, `PropertiesDialog::ListPlugins`/`Secure_Plugin`, and the "Server require a higher viewer version" failure path (only the old SecureVNC auth set `version_warning`)
- ➕ the `msgType` callers (33 in `vncclient.cpp`, 2 in `TextChat.cpp`) drop their third argument; `SendRFBMsg` keeps its `type` parameter, it still writes the message type
- ➕ a viewer that still lists `0xC0A1E5CF` (plugin streaming) in SetEncodings now reaches `vncEncodeMgr::SetEncoding`'s unknown-encoding `default`, like any other unknown pseudo-encoding
- ➕ the Authentication tab rows below the removed "Encryption" box move up 34 units

### Task 12: Windows smoke test (the user runs it)

This test runs on a Windows VM with the build from Task 11. If it fails, bisect over Tasks 5–11.

- [ ] `make installer` installs, and the service starts
- [ ] TigerVNC and RealVNC connect with the VNC password. Keyboard input and the clipboard work
- [ ] with `UseIpv6=1`, a connection works: framebuffer updates and the clipboard or a file transfer (the IPv6 send and receive paths are separate)
- [ ] an RFB 3.3 client connects with the VNC password (`AuthenticateLegacyClient`), and an UltraVNC viewer connects to a server started with `-sc_prompt`
- [ ] an upstream UltraVNC viewer connects. File transfer and server-initiated text chat work. Both depend on the `rfbUltraVNC` marker
- [ ] `netstat -ano` shows only the RFB TCP port for `winvnc.exe`: no 5800 and no UDP
- [ ] every Properties tab opens and has no gaps where controls were removed. Protected Properties open with an existing admin password (libsodium hash)
- [ ] Incoming tab: Manual with a non-default RFB port is saved, and after a restart the server listens and accepts connections there. The Auto/Manual buttons enable and disable the RFB field correctly
- [ ] Log tab: it shows the configured log path, and OK keeps it
- [ ] the service starts with an old `ultravnc.ini` that has the removed keys, with the old HTTP port set equal to the RFB port: the RFB port sends the RFB greeting and serves no HTTP page. With an ini that has MS-Logon on and a VNC password set, the VNC password works
- [ ] `tests/clipboard.exe` from `make clipboard-test` passes

### Task 13: Rewrite README for the fork

Docs.

- [x] `README.md` describes the server-only fork:
  - `make`, `make test`, `make clipboard-test`, `make installer`
  - the supported Windows versions
  - the MS-Logon upgrade note
- [x] the Java viewer, Visual Studio and social-media sections are removed
- [x] the `.gitignore` entries for MSVC, vcpkg, cmake and the deleted directories are removed

## Tandem

| Task | Writer | Reviewer |
|---|---|---|
| 1 | claude | codex |
| 2 | codex | claude |
| 3 | codex | claude |
| 4 | claude | codex |
| 5 | codex | claude |
| 6 | claude | codex |
| 7 | codex | claude |
| 8 | codex | claude |
| 9 | claude | codex |
| 10 | claude | codex |
| 11 | claude | codex |
| 12 | user (Windows smoke test, not run in tandem) | — |
| 13 | codex | claude |
