# Rebrand to NetXMS VNC Server

## Overview

The fork ships as "NetXMS VNC Server", and the README already says so. But the binaries, the service, the paths, the visible text and the installer still say UltraVNC, WinVNC, uvnc or raden. This plan renames everything that a user, an admin or another process on the machine can see. It also turns the site-specific installer files into an obvious, optional bundle folder.

Each task is one commit on main and is green: `make`, `make test` and `make clipboard-test` build. `make installer` works after Task 6. The installer still refers to `winvnc.exe` and the helper exes until Task 6 rewrites it, so Tasks 3–5 may leave the installer stale. Nobody builds a setup between those commits.

## Decisions

- **Names: identifier `nxvnc`, product name "NetXMS VNC Server", vendor folder `NetXMS`.**
  - Service `nxvnc`, display name "NetXMS VNC Server", description "Provides remote desktop access over VNC (RFB)".
  - Exe `nxvnc.exe`. Install dir `Program Files\NetXMS\VNC Server`.
  - Config `ProgramData\NetXMS\VNC Server\nxvnc.ini`. User config `%LOCALAPPDATA%\NetXMS\VNC Server\nxvnc.ini`.
  - INI section `[nxvnc]`. Portable marker `nxvnc.portable`. Log `nxvnc.log`.
  - CompanyName and AppPublisher `Raden Solutions`.
  - Project link: `https://github.com/netxms/vnc-server`. The repo moves there from `alkk/vnc-server`.
- **No backward compatibility and no migration.** Old services, folders, INI sections and window messages are not read and not cleaned up. `MigrateIniToProgramData` and `MigrateServiceIniToProgramData` are deleted (user choice). The README tells admins to uninstall an old UltraVNC or Raden build first. Its `uvnc_service` would keep port 5900 open.
- **Source names stay as upstream.** This covers the `winvnc/` dir, `UltraVNCService.*`, `winvnc.cpp`, class names, resource IDs and include guards. Only runtime identifiers, build outputs and resource contents change, so upstream fixes can still be cherry-picked.
- **One header, `common/branding.h`, holds every name used by more than one file.** These are the folder names, the INI filename, the service name and display name, the `Global\` IPC names, the window message names, the window class names and the mutex name. Names used in only one file stay literals there.
- **setpasswd is folded into `nxvnc.exe -setpasswd <pw>`.**
  - It sets only the full-access password. Empty or `-random` fills each missing slot (`passwd`, `passwd2`) at random.
  - The view-only argument of the old helper (`setpasswd <pw> <pw2>`) is dropped (user choice). The installer never used it.
  - nxvnc.exe validates the password itself, with the same rule as the installer: 1–8 printable ASCII bytes, no `"`, no trailing `\`. Otherwise it exits 1.
- **setcad goes away.** The existing `-softwarecad` switch does the same thing (user choice). It gets early dispatch and a 0/1 exit code, and the installer calls it.
- **Upstream links are removed (user choice):**
  - the tray "Visit us online" submenu, `Open_homepage`…`Open_openhub`, and the `-openhomepage`…`-openopenhub` switches are deleted
  - the About box link points to the project link
- **Loose-file overrides are removed (user choice).** These are `icon1.ico`/`icon2.ico` in the current directory (tray) and `mylogo.bmp` (accept dialog). The embedded resources are always used. Customization goes through the installer bundle only.
- **Viewer-protocol names stay:**
  - `!UVNCDIR-` and `!UVNCPFT-` (file transfer)
  - the Ultra encodings and `rfbUltraVNC*` protocol constants
  - the "UltraVNC Viewer" text that describes the remote side
- **The default desktop name changes from `WinVNC` to "NetXMS VNC Server".** It is sent in RFB ServerInit when the computer-name lookup fails, so viewers see it. That is intended.
- **Artwork comes from `netxms-master/src/client/nxmc/nxmc.ico`** (frames 256/128/64/48/32/16):
  - exe and tray icon: a copy
  - "connected" (flash) icon: a tinted variant with the same frames
  - `IDB_LOGO64`: a 64×64 24-bit BMP, flattened onto the dialog face colour `#F0F0F0`. It is used by the About and accept dialogs and as the default blank-screen logo.
  - Generated once with ImageMagick (`/opt/homebrew/bin/magick`) and committed. The Makefile does not generate artwork.
- **ProgramData folder policy, followed by the server and the installer:**
  - The parent `ProgramData\NetXMS` keeps the default inherited ACL. It is shared with other NetXMS products, and the inherited "Users may create files and folders" right does not reach a protected leaf.
  - The leaf `VNC Server` is always created with the protected SDDL `D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;FRFX;;;BU)`. The service already uses it in `CreateServiceConfigFolder`. Now the admin path of `extractConfig` and `-setpasswd` use it too.
  - The installer trusts a parent when all three hold:
    - it is not a reparse point
    - its owner is trusted (SYSTEM, Administrators, TrustedInstaller, or the installing admin)
    - no other account has DeleteChild, Delete, WriteDAC, WriteOwner, GenericAll or GenericWrite on it (mask `0x500D0040`)

    If the parent fails, setup fails and does not touch the parent. The leaf keeps the current check: full write mask, quarantine, then the protected ACL.
  - The installer also applies the full write mask to the leaf directory itself. Today it checks only the owner of the directory and applies the mask only to `*.ini` files.
  - Ruled out (user decision): a trust check in the server itself. When an admin runs `-install` or `-setpasswd` by hand, the server accepts an existing user-created leaf and INI, as upstream does. Reasons: the INI gives no path to code execution, setting passwords is the admin's job, and the NetXMS deployment is password-less and loopback-only anyway.
- **Folded in because the rename touches the code (user choice):** the service quotes the exe path in the child command it gives to `CreateProcessAsUser`. Before this change, `C:\Program Files\...` was unquoted, with a NULL application name.
- **Out of scope, filed in the backlog:**
  - checked setup steps (`docs/backlog/installer-unchecked-run-steps.md`)
  - the generically named desktop events (`docs/backlog/desktop-named-events.md`)
  - portable-mode removal (`docs/backlog/drop-portable-mode.md`)
  - a separate version number. The version stays as it is.
- **Ruled out:**
  - Renaming source files and dirs, because it breaks cherry-picks.
  - Keeping helper exes under prefixed names.
  - A new `-setcad` next to `-softwarecad`.

## Non-obvious facts from discovery

- **No product registry keys.** All settings are in the INI. The server writes only these keys:
  - the service key and its Description
  - `SafeBoot\Network\<service>`
  - the Microsoft `SoftwareSASGeneration` policy
  - `HKCU\Control Panel\Desktop\WallpaperStyle`, restored by the wallpaper hiding

  The first two follow the service name. The other two are owned by Windows.
- **Service ↔ session worker IPC uses five `Global\` names.** The events are `SessionEventUltra`, `SessionEventUltraCad`, `SessionEventUltraPreConnect` and `EndSessionEvent`, and the mapping is `SessionUltraPreConnect`.
  - Created in `UltraVNCService::monitorSessions`.
  - Opened in `UltraVNCService::wait_for_existing_process`, in `winvnc.cpp` (the `-kill` path and `WinVNCAppMain`), in `cadthread.cpp`, in `vncclient.cpp` (pre-connect) and in `vncmenu.cpp`.
  - Both ends change together.
- **`UltraVNC.Viewer.FileTransferSendPacketMessage` is local.** `HelperFunctions.cpp` registers it, `vncMenu::WndProc` consumes it, and its only sender in `vncclient.cpp` is commented out. It is renamed with the other `nxvnc.*` window messages.
- **Window classes that other processes can find:**
  - `WinVNC Tray Icon`
  - the desktop sink class `WinVNC desktop sink` (window title `WinVNC`)
  - the overlay classes `blackscreen` and `borderscreen`, which `LayeredWindows.cpp` and `vncdesktopthread.cpp` find with `FindWindow`
- **The config path is built in three places:**
  - `extractConfig` in `winvnc.cpp`: it probes the shared path for non-admins and creates it only on the admin/service branch, with single-level `_mkdir` and an inherited ACL.
  - `service_main` in `UltraVNCService.cpp`: it uses `CreateServiceConfigFolder` with the protected SDDL and has the INI name as a literal.
  - the setpasswd `inifile.cpp`.

  The shared helper must keep path construction free of side effects for the probes. It creates the parent and the leaf only on the create path, with the protected leaf SDDL and checked failures. `SHCreateDirectoryEx` applies its security attributes only to the last folder.
- **Arg parsing in `WinMain`:**
  - `SettingsManager::getInstance()` and `extractConfig()` run before the switch loop, and the loop lowercases the whole command line.
  - `winvncFolder`, which `IsPortableMode` needs, is filled only after the singleton is created.

  So `-setpasswd` and `-softwarecad` are dispatched from the original argv: exact token, case kept. The module path is resolved first, and the dispatch runs before the singleton. The dispatch returns directly, because `return2()` touches the singleton. The instance mutex is taken later in `WinVNCAppMain` and is not involved.
- **Password records:**
  - 8-byte fixed-key DES records `passwd`/`passwd2`, read by `SettingsManager::load` through `common/inifile.cpp`.
  - The old helper's random mode chose which slot to fill from the success of each `GetPrivateProfileStruct` read. `IniFile::ReadPassword`/`ReadPasswordViewOnly` return `void` and drop that status, so they must return it.
  - `hash` belongs to the admin-password dialog and is not touched.
  - With `[admin] Secure=1`, `vncEncryptPasswd` uses a machine key that `Myinit()` in `winvnc.cpp` sets up. Factoring that setup out is enough, because `vncEncryptPasswd` sets its own DES schedule.
  - `WritePassword`/`WritePasswordViewOnly` use `strlen` on the ciphertext, so a leading zero byte reads as "delete".
  - The section name is also written directly in `SettingsManager::savePassword`, `saveViewOnlyPassword` and `setAdminPasswordHash`.
  - The old helper ignored the portable marker and `Secure`. The new one honours both.
- **`vncCad::Enable_softwareCAD` returns `void`.** It returns early when `RegCreateKeyEx` or `RegOpenKeyEx` fails, which is what happens when it runs unelevated, and it drops the `RegSetValueEx` result. All three must map to failure.
- **The fallback session launch truncates long commands.** `UltraVNCService::CreateRemoteSessionProcess` converts `app_path` into `WCHAR lpCommandLine[255]`. `Char2Wchar` overwrites its capacity argument and caps at `MAXSTRLENGTH - 1`, and the result is ignored. A quoted long path does not fit.
- **Language DLLs.** `WinMain` loads `languages\winvnclang_%s.dll`, then `winvnclang_%s.dll`, then `vnclang_server.dll`, and `PropertiesDialog::DlgInitDialog` lists `winvnclang_*.dll`. No language DLL is built today.
- **`vncAbout::DialogProc` passes `char configFile[]` to `%ls`.** There are two `extern char configFile[256]` declarations, and both disagree with `MAX_PATH`.
- **The pre-connect heading is drawn into the framebuffer** (`vncDesktop::WriteMessageOnScreenPreConnect`), so viewers see it. The "is controlling your device" text is a tray balloon (`vncMenu::NotifyBalloon`, called from `vncserver.cpp`).
- **`Localization.h` loads strings into fixed buffers.** `sz_ID_SERV_MK_UNREG[64]` is already truncated today, and `sz_ID_NO_PASSWD_NO_LOGON_WARN[140]` overflows by 3 with the longer name. Buffers that a longer string would overflow must be enlarged.
- **Other branding outside the obvious places:**
  - `version.rc2` has `Comments = "UltraVNC - Remote Control for all"`
  - `winvncUsageText` starts with `winvnc`
  - `extractConfig` says "admin must run winvnc first"
  - `ID_WVNC` is `WVNC`
  - the `ID_CAD*` and service prompt strings say "UltraVNC"
- **Makefile:**
  - `all` depends on `BINARIES`, and `-include` reads `ALL_OBJ`. Helper removal must update both.
  - `%.rc.o` depends only on the `.rc` file. The extra resource inputs belong on `$(RES_O)` as prerequisites, so the pattern recipe keeps the `.rc` as its input.
  - `abspath` and `native` (`cygpath -m`, unquoted) split on spaces, and `abspath` treats `C:\…` as relative. `BinDir` and `BundleDir` must therefore be resolved in the recipe shell and quoted. Otherwise `skipifsourcedoesntexist` drops the bundle files without an error.
  - `clean` removes only the files listed in `BINARIES`, so old exes stay in an existing build dir.
- **`ControlServer` in the .iss has two separate checks.** One is the service `PathName` match, which is removed with the foreign-service check. The other is the `Win32_Process` exe-path filter used by stop and remove, which stays, now with `nxvnc.exe`.

## Testing

There are no unit tests for the Windows server code, and `vncauth.c` does not build off Windows. Each task is gated by `make && make test && make clipboard-test` on the macOS cross build.

The branding gate runs on a fresh build dir (`make BUILD=build/check`):
- Scan `nxvnc.exe` with `x86_64-w64-mingw32-strings -a` and with `-a -e l`:
  - case-insensitive, for `uvnc|ultra ?vnc|winvnc|wvnc|raden`
  - for the five exact old values `Global\SessionEventUltra`, `Global\SessionEventUltraCad`, `Global\SessionEventUltraPreConnect`, `Global\SessionUltraPreConnect` and `Global\EndSessionEvent`
  - for `blackscreen` and `borderscreen` as whole strings (anchored), so the new `nxvnc`-prefixed classes pass
- Allowed hits:
  - `!UVNCDIR-` and `!UVNCPFT-`
  - `rfbUltraVNC*` protocol text and the "UltraVNC Viewer" text about the remote side
  - the "Based on UltraVNC" line and the UltraVNC copyright
  - "Raden Solutions"
  - `VNCLOG` function names from unchanged source, for example `WinVNCAppMain`
- After Task 6, a case-insensitive `git grep -iE 'uvnc|ultra ?vnc|winvnc|raden'` over `installer/`, `Makefile`, `README.md`, `PORTABLE_MODE.md` and `.gitignore` may match only:
  - the same allowed text
  - source paths that keep the upstream names (`winvnc/…`, `UltraVNCService.cpp`)
  - the README's "Based on UltraVNC" attribution and its note about old installs

The Windows smoke test is in Post-Completion.

## Tandem

| Task | Writer | Reviewer |
|---|---|---|
| 1 | claude | codex |
| 2 | claude | codex |
| 3 | claude | codex |
| 4 | claude | codex |
| 5 | codex | claude |
| 6 | codex | claude |

## Implementation Steps

### Task 1: Config paths and INI names

**Touches:** server startup (`winvnc.cpp`), service (`UltraVNCService.cpp`), settings (`SettingsManager.cpp`, `common/inifile.*`), Properties and About dialogs.

- [x] `common/branding.h` holds the vendor folder, the product folder, `nxvnc.ini` and `nxvnc.portable`. `INIFILE_NAME` uses it.
- [x] One shared helper builds the shared and per-user config paths with no side effects. A separate create path creates the parent with the inherited ACL and the leaf with the protected SDDL, and reports failure. `extractConfig` (admin branch) and `service_main` use it. `CreateServiceConfigFolder` is folded into it. The INI-name literal in `service_main` is removed.
- [x] `MigrateIniToProgramData`, `MigrateServiceIniToProgramData` and their calls are deleted.
- [x] The INI section `UltraVNC` becomes `nxvnc`, in `common/inifile.cpp` and in the direct writes in `SettingsManager`.
- [x] One shared `configFile` declaration of `MAX_PATH`. The About dialog formats it correctly.
- [x] `make && make test && make clipboard-test` pass.
- ➕ The helper is `winvnc/winvnc/ConfigPaths.{h,cpp}` (`GetConfigLocation`, `CreateSharedConfigFolder`). The two copies of the portable-marker check are merged into its `IsPortableMode`, which, like the INI probes, opens the file for reading (`IsReadableFile`). The service fails to start with the Win32 error when it cannot create the shared folder.

### Task 2: Service, IPC and window identifiers

**Touches:** service, session worker, tray menu, desktop sink, overlays, file-transfer temp dir, log, language loader.

- [x] Service:
  - The service name becomes `nxvnc`. `CreateService` gets the display name separately, and the description changes.
  - The SafeBoot key follows the name.
  - The error title `app_name` is branded.
- [x] The five `Global\` IPC names become `Global\nxvnc_*` constants. Every creator and opener uses them, including `wait_for_existing_process`.
- [x] Renamed:
  - the instance mutex, to `nxvnc_instance` (same scope)
  - the `WinVNC.*` registered messages and the local `UltraVNC.Viewer.FileTransferSendPacketMessage`, to `nxvnc.*`
  - `szAppName` and the tray class
  - the desktop sink class and its title
  - `blackscreen` and `borderscreen`, which get an `nxvnc` prefix, and their `FindWindow` users
- [x] `WinVNC.log` becomes `nxvnc.log`, and the rc checkbox label changes to match. `UVNCTMP` becomes `NXVNCTMP`. The desktop-name fallback becomes "NetXMS VNC Server".
- [x] The language loader and the Properties enumerator use `nxvnclang_*.dll`. The `vnclang_server.dll` fallback is dropped.
- [x] Child command line:
  - `createWinvncExeCall` quotes the exe path.
  - The ANSI command buffer and the wide buffer in `CreateRemoteSessionProcess` are sized for the quoted exe, the quoted INI path and the switches.
  - A conversion failure stops the launch. A failure to marshal a supplied string also stops it. The zero offset of an absent optional field is not a failure.
  - Both fallback branches in `LaunchProcessWin` return the result of `CreateRemoteSessionProcess`, not `TRUE`.
- [x] `make && make test && make clipboard-test` pass.
- ➕ A service installed under a custom `-install` name keeps that name as its display name, because display names must be unique. The default `nxvnc` service gets "NetXMS VNC Server".
- ➕ The broken `Char2Wchar` is replaced with a direct `MultiByteToWideChar` into a buffer of `APP_PATH_SIZE` (`2 * MAX_PATH + 1024 + 64`), the same size as `app_path`. `service_commandline` is read in full (up to the 1023 characters the Properties dialog stores), and a command that still does not fit fails the launch.

### Task 3: `-setpasswd` and `-softwarecad` as exit-code helpers; delete setpasswd and setcad

**Touches:** `WinMain` early dispatch, `vncauth` secure-key setup, `common/inifile`, `cadthread`, Makefile, README build section. Deletes `setpasswd/` and `setcad/`.

The INI that `-setpasswd` writes is the INI the service reads: the exe dir when `nxvnc.portable` is next to the exe, otherwise the shared ProgramData INI, created with the folder policy if it is missing. It is never the per-user INI.

- [x] `WinMain` resolves the module path and handles the exact tokens `-setpasswd [<pw>]` and `-softwarecad` from the original argv, before `SettingsManager::getInstance()` and `extractConfig()`. Both return 0 or 1 directly. The later `-softwarecad` handling in the switch loop is removed.
- [x] `-setpasswd`:
  - Validates the password as described in Decisions.
  - `<pw>` writes `passwd`. An empty value or `-random` fills each slot that is missing or does not read as valid, using a CSPRNG. A CSPRNG failure is an error. `hash` is not touched.
  - Honours `[admin] Secure=1` through the machine-key setup, which is factored out of `Myinit`.
- [x] `IniFile::ReadPassword`/`ReadPasswordViewOnly` return the read status. `WritePassword`/`WritePasswordViewOnly` write exactly 8 bytes, clear the record explicitly, and return the write status.
- [x] `vncCad::Enable_softwareCAD` returns failure when any of `RegCreateKeyEx`, `RegOpenKeyEx` or `RegSetValueEx` fails.
- [x] `setpasswd/` and `setcad/` are deleted, together with their objects, variables and recipes, and they are removed from `BINARIES` and `ALL_OBJ`. The README build line lists only the server exe. The usage text lists `-setpasswd`.
- [x] `make && make test && make clipboard-test` pass on a fresh build dir.
- ➕ `-setpasswd` lives in `winvnc/winvnc/PasswordTool.{h,cpp}`, together with the machine-key setup (`vncSetMachineKey`) that was factored out of `Myinit`. Both helpers must be `argv[1]`: `-setpasswd` takes at most one value, `-softwarecad` takes none, and anything else exits 1.
- ➕ `IniFile` gains `ClearPassword`/`ClearPasswordViewOnly`, which delete the key. `SettingsManager::savePassword`/`saveViewOnlyPassword` use them instead of writing an empty value into the section directly. `SettingsManager::setPasswd`/`setPasswdViewOnly` always copy the 8-byte record (before, a record that started with a zero byte was dropped), and the Properties clear and empty-password paths call the new `clearPasswd`/`clearPasswdViewOnly` (revmux round 1).

### Task 4: Exe name, visible text, links and version resource

**Touches:** Makefile output, `winvnc.rc`, `version.rc2`, `Localization.h`, the manifest, `HelperFunctions.cpp`, `vncmenu.cpp`, `vncabout.cpp`, `vncacceptdialog.cpp`, message boxes and dialogs across the server.

- [x] Build changes:
  - The Makefile builds `$(BUILD)/nxvnc.exe`. The `server` alias, `BINARIES` and the exe rule change together.
  - `$(RES_O)` depends on the manifest, `version.rc2` and `res/*`.
  - The Makefile header comment and the README name `nxvnc.exe`.
- [x] Every visible "UltraVNC Server", plain "UltraVNC" and `winvnc`/`WVNC` in runtime text becomes "NetXMS VNC Server" or `nxvnc`. This covers:
  - the rc captions and string table, including `ID_CAD*`, the service prompts and `ID_WVNC`
  - the `win32_helpers.cpp`, `RulesListView.cpp`, `UltraVNCService.cpp` and `winvnc.cpp` messages and logs
  - the `vncmenu` balloons
  - the `DlgChangePassword`, `vncacceptdialog` and `PropertiesDialog` titles
  - the pre-connect framebuffer heading
  - `winvncUsageText`
  - the `Localization.h` comment defaults

  Specific strings:
  - "UltraVNC Warning" becomes "NetXMS VNC Server - Warning".
  - The tray balloon reads "NetXMS VNC Server is controlling your device…".
  - `IDS_VERIFY_SAME_FOLDER` becomes "Unable to register the nxvnc service".
- [x] `Localization.h` buffers that the longer strings would overflow are enlarged. Their `LoadString` limits use `_countof()`, and the `extern` declarations match. `vncMenu::setToolTip` passes the element count to `LoadStringW`, not `sizeof`.
- [x] The tray "Visit us online" submenu, its `ID_VISITUSONLINE_*` handlers, `Open_homepage`…`Open_openhub`, `OpenWebpageFromApp`/`OpenWebpageFromService` and the `-open*` switches are deleted. The About link text and target change to `https://github.com/netxms/vnc-server`, and `IDC_WWW` is widened so that the link fits.
- [x] The loose `icon1.ico`/`icon2.ico` loads in `vncMenu` are removed. In the accept dialog, these are removed: the `mylogo.bmp` load, its `STM_SETIMAGE` (today it replaces the `IDB_LOGO64` resource image with NULL), `hbmBkGnd` and its cleanup in `WM_DESTROY`.
- [x] VERSIONINFO:
  - ProductName and FileDescription: "NetXMS VNC Server"
  - OriginalFilename `nxvnc.exe`, InternalName `nxvnc`
  - CompanyName `Raden Solutions`
  - Comments: "Based on UltraVNC"
  - LegalCopyright keeps the UltraVNC line and adds Raden Solutions

  The About box shows "NetXMS VNC Server <version>" and "Based on UltraVNC, GPL-3.0-or-later".
- [x] `winvnc.exe.manifest` becomes `nxvnc.exe.manifest`, with assemblyIdentity `NetXMS.nxvnc` and a new description. The `RT_MANIFEST` path changes in the same commit.
- [x] `make && make test && make clipboard-test` pass, and the PE branding gate (see Testing) passes on a fresh build dir.
- ➕ The `ID_VISITUSONLINE_*` defines are deleted from `resource.h` together with the menu. The About title reads "NetXMS VNC Server <version> - x64".
- ➕ The gate's only case-insensitive `uvnc` hit apart from the allowed text is `uvncDesktop`: the string-table length prefix `u` followed by "vncDesktop: Memory device…". It is a false positive.
- ⚠️ Not changed, outside the plan: `LayeredWindows::DoGetBkGndBitmap2` still loads a loose `background.bmp` from the exe folder before the embedded logo. `Load_Localization` loads `ID_CADERROR` into the `CADERRORFILE` and `CADPERMISSION` buffers (upstream bug, both strings are about a `cad.exe` that is not shipped).

### Task 5: NetXMS artwork

**Touches:** `winvnc/winvnc/res/` and the icon reference in `winvnc.rc`.

- [x] Replace the artwork as specified in Decisions:
  - `res/world3a.ico` becomes `nxmc.ico`
  - `res/icon2.ico` becomes a teal variant with identical opacity in all six frames
  - `res/vnc-1.bmp` becomes the flattened 64×64 24-bit BMP
- [x] `winvnc.rc` references the renamed `nxmc.ico`.
- [x] `make` rebuilds the resource object without a clean, and the icon frames in `nxvnc.exe` match the new files.

### Task 6: Installer and bundle folder

**Touches:** `installer/`, Makefile `installer` target, `.gitignore`, README, `PORTABLE_MODE.md`.

- [x] `installer/UltraVNC_raden_x64.iss` becomes `installer/nxvnc.iss`:
  - AppId `NetXMS-VNC-Server`, AppName "NetXMS VNC Server", AppPublisher `Raden Solutions`
  - install dir `{autopf}\NetXMS\VNC Server`, output `nxvnc-<version>-x64-setup`
  - service `nxvnc`, firewall rule "NetXMS VNC Server"
  - temp scripts `nxvnc_*.ps1`
  - no `[InstallDelete]`
  - `[Run]` calls `nxvnc.exe -softwarecad`, then `-setpasswd "…"`, then `-install`
- [x] The parent trust check and the parent creation follow the folder policy, and run before the leaf is inspected, created or quarantined. The leaf check also applies the full write mask to the leaf directory itself.
- [x] The `ControlServer` check mode, `ServerForeign` and the service `PathName` match are removed. The `Win32_Process` filter for stop and remove stays, with `{app}\nxvnc.exe`.
- [x] `installer/raden/` is replaced by `installer/bundle/`:
  - `README.md` lists `nxvnc.ini`, `logo.png` and `blank.txt`. Each file is optional and is installed only when the target has none.
  - `.gitignore` ignores `installer/bundle/*` except the README.
  - The .iss uses `#ifndef BundleDir` / `#define BundleDir "bundle"` / `#endif`.
  - The Makefile has `BUNDLE ?= installer/bundle`. The recipe resolves `BUNDLE` and `BinDir` to quoted native absolute paths in the shell (for example with `cygpath -w`).
- [x] README:
  - "Build the installer" uses the new names, `BUNDLE=` and the new switches.
  - It adds the note to uninstall an old UltraVNC or Raden build first.

  `PORTABLE_MODE.md` uses the new names and paths, and it no longer promises automatic migration from the install folder.
- [x] Both branding gates (see Testing) pass. `make && make test && make clipboard-test` pass.
- ➕ Setup creates a missing leaf with the protected DACL in the creation call. For an existing trusted leaf it applies the protected DACL before resetting descendants to inherited permissions.
- ➕ Tested compiler arguments with mock `cygpath` and `ISCC` commands for the default bundle, a Windows path with spaces, and a UNC path. The Windows installer build and smoke checks remain pending.

## Post-Completion

The user runs these checks on Windows after Task 6:

**Install and folders**
- Clean install on a machine with no `ProgramData\NetXMS`:
  - the `nxvnc` service runs, with display name "NetXMS VNC Server"
  - the files are in `Program Files\NetXMS\VNC Server`
  - the INI is `ProgramData\NetXMS\VNC Server\nxvnc.ini`, with a `[nxvnc]` section
  - the leaf has the protected ACL
  - a viewer connects
- `ProgramData\NetXMS` owned by a standard user: setup refuses.
- `ProgramData\NetXMS` owned by Administrators, with a Delete ACE for Users: setup refuses.
- A leaf `VNC Server` owned by Administrators, with a write ACE for Users: setup quarantines it.
- A normal `ProgramData\NetXMS` with only the inherited ACL: setup accepts it.
- A standard user starts `nxvnc.exe` three ways: with no per-user INI, with an existing per-user INI, and with `nxvnc.portable` next to the exe. The selected INI must be the same as before the refactor.

**Passwords**
- `/setpasswd=MiXeD12`: the viewer logs in with the exact case.
- With no `/setpasswd`, both slots are filled.
- One valid slot and one missing slot: `-setpasswd -random` run twice. The valid slot and `hash` stay unchanged.
- The `passwd` record written by `nxvnc.exe -setpasswd abc` is the same as the record the old `setpasswd.exe abc` wrote. Capture the old record from a pre-rebrand build.
- A password whose ciphertext starts with a zero byte, then clear it in the Properties dialog and reload. Both work.
- `[admin] Secure=1` seeded, then `-setpasswd`, then a viewer login through the service worker.
- `-setpasswd` from another working directory with `nxvnc.portable` next to the exe: only the portable INI changes.
- Each case exits 1 (checked with `start /wait`): `-setpasswd 123456789`; without elevation, `-setpasswd abc`, `-setpasswd` with a slot missing, and `-softwarecad`. Without elevation, `-setpasswd` with both slots valid writes nothing and exits 0. `-softwarecad` with elevation sets `SoftwareSASGeneration=1` and exits 0.

**Bundle**
- The default `installer/bundle` with all three files.
- `make installer BUNDLE="C:\path with spaces\site"`.
- In both cases, each file is installed only when the target has none.

**Service worker and IPC**
- The worker starts in the console session from the quoted path.
- With a long install path, force the `CreateRemoteSessionProcess` fallback. A debugger attached to the service process (for example WinDbg on `nxvnc.exe -service`) breaks in `CreateRemoteSessionProcess`, and the worker process starts in the session. `vnclog` is not configured in the service process, so a log line would not appear.
- Ctrl+Alt+Del, pre-connect, a tray restart, logoff and `nxvnc.exe -kill` all work.
- A file transfer and a folder transfer with an UltraVNC viewer work (the protocol prefixes and `NXVNCTMP`).

**Upgrade and uninstall**
- On a machine with the old Raden build installed, the README note applies. After the old build is uninstalled, `nxvnc` listens on 5900.
- Uninstall removes the service and the firewall rule and keeps `ProgramData\NetXMS\VNC Server`.

**Artwork**
- The tray icon, the connected icon, the About box, the accept dialog logo and the default blank-screen logo show the NetXMS artwork.
