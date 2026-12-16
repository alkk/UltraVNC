# Separate settings app

## Overview

The settings dialog is built into the server: the tray icon of the service worker (which runs as SYSTEM with the winlogon token) opens `PropertiesDialog`, which writes the INI and pushes some values live into `vncServer`. Replace this with:

- `nxvnc.exe`: the service and its worker only. No tray icon, no app mode, no dialog. The worker reads `%ProgramData%\NetXMS\VNC Server\nxvnc.ini` when it starts.
- `nxvnc-settings.exe`: a separate app with a `requireAdministrator` manifest, started from a Start menu shortcut. Buttons **Save** (write the INI), **Save & apply** (write the INI, then the service replaces its worker process), **Cancel**.

## Decisions

- The tray icon and menu are removed. List/Kill clients, Add New Client, About, the reboot items and the service items go with it. Nothing in the server starts the settings app, so the SYSTEM worker never launches a UI.
- App mode (`-run`, start with no switch, `-settings`) and the per-user `%LOCALAPPDATA%` INI are removed. `-config` stays.
- "Save" takes effect when the worker process starts next (service start, session change). On a user change inside the same session the worker keeps its process and does not re-read the INI. Documented; no pending-copy file.
- Apply does not stop the service. The app sends a user-defined service control code; the service ends its worker and starts a new one. A logoff (lock/logoff on disconnect) or a killed settings app cannot leave the service stopped. When the service is stopped, Save & apply starts it. SCM recovery actions are not an alternative: a requested stop is not a failure.
- `-install` sets SCM failure actions (restart) for crashes, also on an existing service (upgrade).
- No special lock/logoff handling during apply: the last viewer's disconnect does what the admin configured.
- No live updates: the worker takes settings at start only. `UpdateServer` and the `m_server` calls in the dialog go.
- Removed from the dialog: the Service tab, the Administration tab (admin password, `AllowUserSettingsWithPassword`), the live log view, Network **START**, Log **SHOW ALL**, the tray popup options on the Notifications tab, and the Misc tab's tray controls (`DisableTrayIcon`, `AllowShutdown`, `AllowEditClients`). Kept: log checkbox and path, Frame and OSD (OSD is border text, it does not depend on the tray), Rules **CHECK**.
- Rules CHECK uses the rule matching of `vncServer::VerifyHost`, moved to a shared header-only pure function: the pattern walk, the `QuerySetting=4` empty-list default and the `QuerySetting=2` query → reject mapping. The start-up grace period (`QueryDisableTime` auto-accept) is a boolean argument: the worker passes its state, CHECK passes false. The blacklist and the clock stay in `VerifyHost`. The function gets a host test.
- The existing dialog code moves into the new exe (not a rewrite). Shared sources are compiled once and the same objects are linked into both exes; no static library.
- The settings exe links only: `SettingsManager`, `vnclog`, `stdhdrs`, `common/inifile`, `common/win32_helpers`, `common/d3des.c`, `ConfigPaths`, `PasswordTool`, `vncauth.c`, `vncOSVersion`, and its own `PropertiesDialog`, `RulesListView`, `DlgChangePassword`, `WinMain`. The stripped dialog must not call into `HelperFunctions`, `credentials`, `vncServer`, `vncMenu`, `UltraVNCService` or `vncConnDialog`, and must not use `sz_ID_*` strings (they are filled from the server's string table). `HelperFunctions.o` alone pulls in almost the whole server.
- Save and Save & apply close the dialog on success; on any error it stays open with the message, and Save & apply can be pressed again. Save & apply is always enabled (no dirty-state gating), so an earlier Save can be applied.
- At commit, password slots the admin did not change are taken from the INI as it is on disk then (converted when `Secure` changed), not from the values loaded when the app started: a `-setpasswd` run while the app is open is not rolled back. `AuthHosts` is written only when the rules were edited: `RulesListView::init` tokenizes the list with `strtok_s` and `getAuthHost` rebuilds it, which changes the meaning of the raw text: for host `10.1`, `:-10` accepts and `-10` rejects.
- A forced worker kill is reported to the Windows Application event log (`ReportEvent`, source `nxvnc`), always, independent of `DebugMode`. The service does not open `nxvnc.log`: `VNCLog` uses one fixed file name opened with `FILE_SHARE_READ` only, so a service handle would lock the worker out.
- CHECK tests the raw `AuthHosts` text until the rules are edited; after an edit it tests the same serialization Save writes.
- After a successful commit the staged password flags, the rules-edited flag and the `Secure` baseline reset, so a retried Save & apply without edits writes nothing stale. A failed commit resets nothing.
- `ID_CLOSE` becomes an internal command without the YES/NO prompt: the SYSTEM worker shows no question.
- The settings app supports only the service named `nxvnc` with the ProgramData INI. `-install <name>` (another service name, `<name>.ini`) still exists in the server but is not supported by the app.
- Removed INI keys: `AllowProperties`, `AllowUserSettingsWithPassword`, the admin password hash, `DisableTrayIcon`, `AllowShutdown`, `AllowEditClients`. An existing INI keeps them as unknown keys.
- Not done: restricting `-service_run` to SYSTEM. Running it by hand gives nothing the removed app mode did not.

## Facts found in discovery and review

- Startup depends on the dialog: `vncServer::vncServer` overwrites the loaded password with an empty one, and `PropertiesDialog::Init` → `UpdateServer` (called in `vncMenu::vncMenu` after `AddNotify`) reloads the INI and starts the listener with `EnableConnections`. `UpdateServer` applies its values in two passes; `SetPort` and `SetAutoPortSelect(true)` each call `EnableConnections` themselves. `RefreshLocalInputBlock` and `SetNoScreensaver` do nothing until `m_desktop` exists. `EnableRemoteInputs` revisits existing clients.
- `WinVNCAppMain` creates one `vncServer` but loops over `imp_desktop_thread`, which creates a new `vncMenu` each time (`updateUser` ends the thread on a user change). A startup apply in the `vncMenu` constructor runs again on every recreation unless guarded.
- The listener must start after `AddNotify`: `vncServer::Authenticated` and `RemoveClient` only post to subscribed windows, and those handlers hide/restore wallpaper, effects, font smoothing, Aero and arm the 30 s RDP reset timer.
- `vncMenu` is more than the tray. It must stay a hidden top-level window with `MENU_CLASS_NAME` and `G_MENU_HWND`: `postHelper::FindWinVNCWindow` uses `FindWindow`, and end-session broadcasts reach only top-level windows (not `HWND_MESSAGE`). Timer 1 (5 s) is today the only thing that wakes `imp_desktop_thread` when idle (it checks the stop event only after a dispatched message); it also retries `ClientTimerReconnect`, which today fires only when `IsIconSet` is true. `vncClient::~vncClient` sends `ID_CLOSE`, `-kill` posts `ID_CLOSE_SILENT`: both must keep setting `fShutdownOrdered`, or a bare `PostQuitMessage` only recreates the desktop thread. `ID_CLOSE` shows a YES/NO prompt in service mode.
- `vncmenu.h` holds `PropertiesDialog`, `vncAbout`, `vncListDlg` by value; `vncMenu::updateList` references `listDlgHwnd` from `vncListDlg.cpp`; `updateMenu` reads the tray-only getters. `vncServer::AddClient`, `Authenticated` and `RemoveClient` call `NotifyBalloon` / `updateList`. `vnclog` calls `PropertiesDialog::LogToEdit`. `vncabout` and `vncListDlg` are used only by the tray; `buildtime.cpp` (and its `FORCE` relink rule) only by `vncabout`. `vncConnDialog` is also used by the `-connect` / repeater message paths and stays. `IDB_LOGO64` is used by `IDD_ACCEPT_CONN` too.
- `SettingsManager::save` returns early on `AllowProperties=0`, ignores write failures, does not write the password records (the password buttons write them at once via `savePassword`, so Cancel does not undo them), and reads log mode/level from the live `vnclog`. `load` ignores failed password reads. `onTabsAPPLY` re-encrypts both slots when `Secure` changes. The lock key is `[admin] LockSetting` (singular).
- With `LoopbackOnly=1` (the default since the clean-install change) `DlgInitDialog` skips `RulesListView::init`, but CHECK and `onTabsAPPLY` still read the list: a Save can erase `AuthHosts`. `setAuthhosts` copies into a fixed 1,280-byte buffer. `RulesListView` opens its edit dialog with no owner and closes it with `DestroyWindow`. `onCommand` calls `savePassword` / `saveViewOnlyPassword` from six password handlers; CHECK calls `m_server->VerifyHost`.
- The dialog's `InitDialog` has a separate admin-password gate; `DlgInitDialog` / `onTabsAPPLY` open the log file and call `vncMenu::updateMenu`; `onCommand` calls `ShowDlg(NULL, …)`, so the password dialog has no owner. `IDC_APPLY` is disabled until an edit. `DlgChangePassword::ShowDlg` returns `DialogBoxParam`'s result: `-1` is a creation error. `helper::yesUVNCMessageBox` imports `TaskDialogIndirect`, which needs Common Controls v6 in the manifest.
- Service internals: `monitorSessions` declares a local `hEvent` that hides the static one `control_handler_ex` signals; `control_handler_ex` also signals `hEndSessionEvent`, which `monitorSessions` creates and closes per pass while the service stays `RUNNING`; `wait_for_existing_process` uses the static `hEvent` as scratch. On stop the service signals the worker, waits 15 s and ignores the result, so `STOPPED` can come with the worker alive. `TerminateProcess` is asynchronous. The worker resets the session event at startup (can discard a real stop), and the service sets it before the first launch (`OlddwSessionId` 99). The RDP preconnect selection loop waits for exit without a limit and checks only `IsShutdown`. `wait_for_existing_process` loops with no limit. `createWinvncExeCall` uses the previous `kickrdp` / `clear_console` values as defaults; `LaunchProcessWin` keeps a static retry counter. `service_main` and `monitorSessions` each sleep 3 s. `service_main` ORs `SERVICE_CONTROL_PRESHUTDOWN` (a control code) into `dwControlsAccepted` instead of `SERVICE_ACCEPT_PRESHUTDOWN`. `install_service` returns on `ERROR_SERVICE_EXISTS`, and the installer's upgrade keeps the registration. The service process configures no log; `VNCLog` opens a fixed `nxvnc.log` with `FILE_SHARE_READ` only.
- SCM refuses user-defined controls while the service is `START_PENDING` / `STOP_PENDING` (`ERROR_SERVICE_CANNOT_ACCEPT_CTRL`).
- Installer: `nxvnc.exe` is the last `[Files]` entry and carries the `SetRequestedPassword` hook; `CloseApplications=no`; `DisableProgramGroupPage=yes` and no `[Icons]` section.
- Build: `WARN := -w` hides warnings; `make test` runs only its first prerequisite (`$<`).

## Verification

Every task is gated by `make -j8` (all binaries) and `make test` passing. From Task 3 `make test` also runs the rule-matching host test. The Windows paths have no host-testable unit; manual cases are under Post-Completion. No installer is built from a commit between Task 2 and Task 5: before Task 4 there is no settings UI, and Task 4's dialog still writes passwords at once and rewrites `AuthHosts` on every Save, as today's dialog does.

## Implementation Steps

### Task 1: Service applies a worker restart on request

Service, worker loop. A shared header defines the user-defined control code (one value in 128–255); Task 6 uses it.

- [x] `service_main` creates a service-lifetime wake event, a durable stop flag and an apply-pending flag before reporting `RUNNING`; the accepted-controls mask uses `SERVICE_ACCEPT_PRESHUTDOWN`. `control_handler_ex`: stop/shutdown/preshutdown sets the stop flag and the wake event; the apply code, accepted only while `RUNNING`, sets the apply flag and the wake event. Stop wins over apply. The handler touches no per-pass handle (`hEndSessionEvent` stays local to `monitorSessions`). Only `monitorSessions` signals the worker's `NXVNC_EVENT_SESSION`; the shadowing local `hEvent` goes, `wait_for_existing_process` uses a local handle
- [x] Both wait sets in `monitorSessions` include the wake event. On apply: end the worker, return; `service_main` re-enters at once without its 3 s sleep (the 3 s delays stay for a cold start only, no sleep ignores a pending stop). The apply flag is cleared right before the INI reads (`rdpmode`, `kickrdp`, `clear_console`); an apply arriving later causes another pass
- [x] Re-entry is a fresh start: absent INI keys default to 0, `LaunchProcessWin`'s retry counter resets. `wait_for_existing_process` runs only at service start and a stop interrupts it
- [x] One bounded worker-exit routine used by stop, apply, session change and the RDP preconnect selection loop: signal, wait, `TerminateProcess` when still running, wait again for confirmed exit, close and clear both `ProcessInfo` handles, check stop/apply before any launch. `STOPPED` is reported only after confirmed exit. A forced kill goes to the Application event log
- [x] The service clears the worker event right before each launch (never the wake event); the `SetEvent` before the first launch goes. Worker: no `ResetEvent` at startup in `WinVNCAppMain`; `imp_desktop_thread` waits on its message queue and the session event together (`MsgWaitForMultipleObjects`), so a stop or apply is seen without waiting for timer 1
- [x] `install_service` sets `SERVICE_CONFIG_FAILURE_ACTIONS` (restart after 5 s, 5 s, 30 s, reset after one day) on a new and on an existing service; a failure is reported
- [x] `make -j8` and `make test` pass

➕ `NXVNC_CONTROL_APPLY` is 128 in `common/branding.h`. The SCM handler queues the existing console reconnect work so its delays cannot block stop or apply. The separate `-kill` command retains its cross-desktop event signal.

⚠️ The service waits 15 s for a clean worker exit and up to 5 s after forced termination. If it still cannot confirm exit or a successful launch returns no usable process handle, it logs an error and exits without reporting `STOPPED`, leaving recovery to SCM. Windows runtime checks remain under Post-Completion.

### Task 2: Worker without tray, dialog and app mode

Server: startup, `vncMenu`, command line, config selection, build.

- [x] `vncServer::vncServer` no longer overwrites the password. One `vncServer` method applies the settings `UpdateServer` applied, once per server (a recreated `vncMenu` does not repeat it, also after a failed bind): `m_port` set directly, then a single `EnableConnections`, failure logged; no INI reload. It is called in `vncMenu::vncMenu` where `m_properties.Init` was, after `AddNotify`; every new window still subscribes
- [x] `vncMenu` becomes a hidden top-level window: icon, menu, balloon, tooltip, `WM_TRAYNOTIFY`, the menu `WM_COMMAND` items, `updateList`, `updateMenu`, the by-value `m_properties` / `m_about` / `m_ListDlg` and their includes, `IconFaultCounter`, `WM_USERCHANGED` → `UpdateServer` and `WM_TASKBARCREATED` go. Kept: timer 1 with `updateUser`'s user-name check and the reconnect retry (without the `IsIconSet` condition), timer 2, `AddNotify` and the `WM_SRV_CLIENT_*` handlers, `ID_CLOSE` / `ID_CLOSE_SILENT` as internal shutdown commands that set `fShutdownOrdered` with no prompt, end-session/close/destroy, the posted connect/repeater/reconnect messages with the `AllowInjection` gate. Every teardown calls `RemNotify` and clears `G_MENU_HWND`
- [x] Remove the `NotifyBalloon` / `updateList` callers in `vncServer`; remove `vncabout`, `vncListDlg`, `buildtime.cpp` with its `FORCE` relink rule, the tray menu and the tray-only resources (`IDI_FLASH`, `IDD_ABOUT`, `IDD_LIST_DLG`); keep `IDB_LOGO64` and the `ID_CLOSE*` constants; `vnclog` loses the `LogToEdit` hook
- [x] `winvnc.cpp`: `-run`, the no-switch start and `-settings` go; `extractConfig` selects `-config` or the ProgramData INI, no per-user INI, no `showSettings`. Usage text in `winvnc.h` updated
- [x] `PropertiesDialog.cpp`, `RulesListView.cpp`, `DlgChangePassword.cpp` leave `SERVER_SRC` (files stay for Task 4); `make -j8` and `make test` pass

➕ `vnclog` drops `LL_LOGSCREEN` lines (they went only to the dialog's log view) and no longer lets `ShowAllLogs` divert every line away from the log file. `nxvnc.exe` with no arguments shows the usage text. `res/icon2.ico` (`IDI_FLASH`) and the balloon window message go with the tray.

### Task 3: Shared settings core

`SettingsManager`, rule matching, build. Host test.

- [x] Header-only rule matcher with a portable result enum and standard types (no Windows or omnithread headers); `VerifyHost` keeps the blacklist and clock, maps the result to `vncServer::AcceptQueryReject`, and passes its grace state. Host test in `tests/` pinning: for host `10.1`, `-:+10` accepts and `+10:-` rejects (last match wins, bare sign matches all); `-10.1` rejects `10.1` and `10.1.2`, accepts `10.10.2`; `QuerySetting=4` with an empty list queries, unmatched `-11` accepts `10.1`; `?10` with `QuerySetting=2` rejects also in grace; `QuerySetting=4` queries outside grace and accepts in grace; `:-10` accepts and `-10` rejects `10.1`; malformed input
- [x] `make test` runs every host test executable and rebuilds them when the matcher header changes
- [x] `SettingsManager` loses the admin password, `AllowUserSettingsWithPassword`, `AllowProperties`, `DisableTrayIcon`, `AllowShutdown`, `AllowEditClients`, `ShowSettings`, `PasswordDlgProc`, the `credentials` and libsodium use. libsodium leaves the build
- [x] Log mode, level and path are `SettingsManager` fields (level setter added); `save()` writes those, not the live `vnclog`
- [x] `save()` commits atomically and returns an error: copy the current INI (or start empty when missing) to a temp file in the same folder, write all settings and `Secure`, write the password records and `AuthHosts` that the caller marks as changed (the caller says which: a slot, both, or none; the same for `AuthHosts`), replace with `MoveFileEx(MOVEFILE_REPLACE_EXISTING)`; on any failure the INI is unchanged. Unknown and INI-only keys (`BlankOnConnect`) survive. `savePassword` / `saveViewOnlyPassword` stay until Task 5 (the dialog still calls them)
- [x] `make -j8` and `make test` pass

➕ `HostRules.h` provides `host_rules::Match(host, rules, querySetting, inGrace)` and `host_rules::Result::{Accept, Query, Reject}`. The worker checks for a null hostname before the blacklist walk. The matcher skips malformed rules as before, without writing a log message.

➕ `DWORD SettingsManager::save(Changes changes)` returns `ERROR_SUCCESS` or a Win32 error. `SettingsManager::Changes` has three flags in order, `password`, `viewOnlyPassword`, and `authHosts`. All default to false. Task 4 can call `save({true, true, true})`. A marked empty password clears its key. The caller handles conversion when `Secure` changes. INI-only keys stay in the copied file. Failed password reads clear the corresponding in-memory slot.

### Task 4: nxvnc-settings.exe with Save and Cancel

Settings app, resources, build.

- [x] New target `nxvnc-settings.exe` in `BINARIES`, its objects in `ALL_OBJ`, resource objects depending on their header and manifest. `WinMain` defines `hInstResDLL`, `winvncFolder`, `configFile` (ProgramData INI); initializes common controls; holds a named mutex for setup; creates the config folder with `CreateSharedConfigFolder` when missing; calls `vncSetMachineKey`; loads settings. Own `.rc` with the dialog templates it uses (incl. `IDD_CHANGE_PASSWORD`, `IDD_EDIT_IP_ACESS_CONTROL`) and `IDI_WINVNC`; own manifest copied from `nxvnc.exe.manifest` (Common Controls v6, DPI) with `requireAdministrator`. The server `.rc` drops the templates only the dialog uses. Link set as in Decisions
- [x] `PropertiesDialog` without `m_server`, `Init`, `UpdateServer`, `ShowImpersonateDialog`, `LogToEdit`, the admin gate in `InitDialog`, the Service and Administration tabs, Network START, Log SHOW ALL, the Misc tray controls, the Notifications tray popup options, `updateMenu` calls, `sz_ID_*` strings; OSD labelled as border text; includes `vncpasswd.h` directly. It does not open the log file
- [x] One collection function reads all tabs into `SettingsManager` without closing anything. Save = collect + `save()`, marking both password slots and `AuthHosts` as changed (today's behaviour; Task 5 narrows it); `EndDialog` only on success, otherwise the error stays shown. Cancel, the close box and Alt+F4 close without writing. The OK/Apply wiring that destroys the tab windows goes. The password buttons keep writing at once in this task
- [x] CHECK calls the shared matcher with the list's current text and query setting (grace false), no `m_server`
- [x] `make -j8` and `make test` pass

➕ The APPLY button goes in this task: the dialog has Save (`IDOK`) and Cancel, so the `IDC_APPLY` dirty-state gating is already gone. Task 6 adds the Save & apply button. The settings exe has its own version resource (the UAC prompt shows its description). `NXVNC_SETTINGS_MUTEX` in `common/branding.h` names the mutex for Task 7's `AppMutex`. The Misc, Network, Log and Notifications tabs are compacted where controls left.

### Task 5: Password staging and rules

Settings app.

- [x] Passwords: set/clear are staged in memory in one known `Secure` mode and converted once at commit; unchanged slots come from the INI on disk at commit; Cancel discards. The `savePassword` calls in `onCommand` and the `Secure` conversion in the collection go; `savePassword` / `saveViewOnlyPassword` leave `SettingsManager` when nothing else uses them (`-setpasswd` keeps its own write path). `ShowDlg` gets the dialog as owner and is accepted only on `TRUE`
- [x] Rules list initialized also with `LoopbackOnly=1`. Rules count as edited only after a successful add, edit, remove or move up/down of a real selection (the last matching rule wins, so order matters; a move at the boundary or with no selection is not an edit); only then is `AuthHosts` written, with the length checked against the setting's buffer. CHECK uses the raw `AuthHosts` until an edit, then the serialization Save writes. `RulesListView`'s edit dialog gets the settings dialog as owner and closes with `EndDialog`
- [x] After a successful commit the staged flags and the `Secure` baseline reset; a failed commit resets nothing
- [x] `make -j8` and `make test` pass

➕ Staged passwords are held as plain text and encrypted once at commit with the `Secure` value being written. An unchanged slot is rewritten only when the `Secure` on disk differs from the new one, from the record on disk at commit. So there is no separate `Secure` baseline: after a successful commit the disk matches, and a retry converts nothing. `PropertiesDialog::commit` holds the commit for Task 6's Save & apply; a rule list longer than `SettingsManager::AuthHostsSize - 1` fails the commit with its own message. A successful edit that leaves a rule unchanged still counts as an edit.

### Task 6: Save & apply

Settings app.

- [x] Save & apply = the Save commit, then off the UI thread: open `nxvnc` (query status, query config, start, user-defined control). Running → send the control code; success = accepted. Stopped → disabled start type is an error, else `StartService` and wait for `RUNNING` up to 45 s. Missing service, pending state, refused control, timeout → "Settings saved, but not applied: <reason>", dialog stays open
- [x] Save & apply always enabled (the `IDC_APPLY` dirty-state gating goes). While apply runs: editing, buttons, Cancel, the close box and Alt+F4 are blocked; a second press is ignored. Dialog closes on success
- [x] `make -j8` and `make test` pass

➕ The apply runs on a worker thread that posts its result back to the dialog. While it runs, the tabs, all three buttons and the system menu's Close are disabled, and `IDCANCEL`, `IDOK`, `IDC_APPLY` and `WM_CLOSE` are ignored. `ERROR_SERVICE_ALREADY_RUNNING` from `StartService` is treated as started: the service reads the INI written before the start. A stop during the 45 s wait reports the service exit code.

### Task 7: Installer and documentation

Installer, README.

- [x] `nxvnc.iss`: `[Files]` entry for `nxvnc-settings.exe` with `{#SignFlag}`, before the `nxvnc.exe` entry; `[Icons]` shortcut `{autoprograms}\NetXMS VNC Server Settings`; `AppMutex` with the app's mutex name so setup asks to close an open settings app
- [x] `README.md`: Build lists both binaries. Configuration: `-config` or the ProgramData INI; the settings app (admin, UAC), Save versus Save & apply ("a saved change takes effect when the worker process starts next"; apply disconnects viewers; lock/logoff on disconnect applies); recovery actions. The per-user INI item and the tray/Properties text go
- [ ] `make installer` builds on Windows
- [x] Move this plan to `docs/plans/completed/` after the revmux branch review

➕ Setup checks the global settings mutex across Windows sessions. The Makefile header and review profile also list both executables.

⚠️ `make -j8` and both host tests passed on macOS. Signed and unsigned installer dry runs passed. Static checks matched the packaged executables, embedded manifests, mutex, shortcut, signing flags and password hook order. The actual `make installer` stopped at the missing MSYS2 `cygpath` command. The Inno Setup build and runtime checks below still need Windows.

## Branch review

revmux `comprehensive`, round `01-initial`, 4 of 4 sources. Triage agreed between Claude and Codex:

- Fixed: Save, apply and start-up errors share one `ErrorText` format (own commit). The README `-config` sentence now says the worker takes the first `-config` and the service passes the ProgramData INI first (Task 7). `collectTab` read three timeout fields with a 600-character limit into 256-byte buffers (pre-existing, now in an elevated exe; Task 4). The app now refuses an INI that exists but cannot be read, instead of loading defaults that a Save would write over it (pre-existing; Task 4).
- Backlog: `worker-kill-event-no-message-file.md` (the event source has no registered message file). `manual-port-range-unchecked.md` now points at `collectTab`.
- ⚠️ Not done in the run: `secure-toggle-keeps-old-records.md`, `settings-switch-skips-machine-key.md` and `setport-keeps-old-listener.md` are resolved by Tasks 5, 2/4 and 2. Claude proposed deleting them; Codex held that deleting files the run did not create is the user's call. They are left for the user.
- ⚠️ Pre-existing bugs for the issue tracker, filed after the run: the QueryIfNoLogon checkbox stores the inverse of what it shows; the rule editor accepts `a.b.c.` templates that the matcher never matches.
- Skipped as immaterial (verifier's reasons kept): the copy-and-replace window against a concurrent `-setpasswd`, a stop during orphan recovery, the RDP selection path keeping the pass's `rdpmode`, a failed password read during a `Secure` change, CHECK in a second open instance.

## Post-Completion

Manual verification on Windows (installer build, service installed):

1. Settings app: UAC prompt; a non-admin cannot start it without admin credentials. Start menu shortcut works. The password dialog is modal to the settings window; a mismatched password shows the validation message.
2. Rules with `LoopbackOnly=1`: existing `AuthHosts` survive an unrelated Save byte for byte (also a list such as `:-10`); CHECK on `10.1` with untouched `:-10` accepts, after an edit it shows what the saved list gives; CHECK matches what a connection gets; turning loopback off and editing rules in the same Save works. Reorder only: start with `-:+10`, move `+10` up: CHECK on `10.1` changes from accept to reject; after Save and reopen the INI has `+10:-` and CHECK rejects.
3. Passwords: distinct full and view-only passwords; change + `Secure` toggle, clear + toggle, change then Cancel (INI unchanged), forced write failure (read-only INI) + retry; `-setpasswd` while the app is open, then Save of an unrelated change keeps the new password; a viewer authenticates with the saved password. Missing INI; unknown section and `BlankOnConnect=0` survive a Save.
4. Save only: the running worker keeps old settings, also after a user change in the same session (same worker PID); after a session switch or apply they take effect. A changed log path is used only by the next worker.
5. Save & apply with the service running (viewer disconnected, new worker serves the new port; service PID unchanged), stopped (started), disabled (error, dialog open), missing; Save & apply without edits applies an earlier Save; failed apply + retry without editing (with a `-setpasswd` run in between: the new password stays); close box and Alt+F4 blocked while applying.
6. Idle worker: apply and service stop finish within a few seconds. Deliberately stalled worker (debugger break): apply ends with a forced kill in the Application event log (with `DebugMode=0`; worker file logging still works while the service runs), service stays `RUNNING`, new worker starts. A second apply during teardown, a stop during apply (no relaunch after stop), an apply during RDP preconnect selection.
7. A worker started with `LockSetting=1` (then `2`) and `clearconsole=0`, one viewer connected, apply of an unrelated change: lock / logoff happens, the service keeps running, the new worker serves the next session.
8. Service crash (kill the service process): SCM restarts it. `sc qfailure nxvnc` shows the actions on a clean install and after an upgrade.
9. A viewer connecting right after the worker starts gets wallpaper/effects handling and blank-on-connect. Accept-connection prompt (`QuerySetting=4`) and the OSD border work without a tray.
10. Reverse connect with retry (`-autoreconnect -connect`), repeater, `-kill`, session switch (logon/logoff/fast user switching), RDP mode preconnect selection.
11. `nxvnc.exe` with no arguments, `-run`, `-settings`: no server and no dialog start; a quoted `-config "<path>"` works; an existing `%LOCALAPPDATA%` INI is ignored.
12. Upgrade with the settings app open: setup asks to close it.

## Tandem

| Task | Writer | Reviewer |
|---|---|---|
| 1 | codex | claude |
| 2 | claude | codex |
| 3 | codex | claude |
| 4 | claude | codex |
| 5 | claude | codex |
| 6 | claude | codex |
| 7 | codex | claude |
