# Drop portable mode

Backlog item: [docs/backlog/drop-portable-mode.md](../backlog/drop-portable-mode.md)

## Overview

The server, the service and `-setpasswd` look for the marker `nxvnc.portable` next to the exe (`IsPortableMode` in `winvnc/winvnc/ConfigPaths.cpp`). With the marker, they use `nxvnc.ini` in the install folder and not the shared ProgramData INI. The product is installed only as a service by the installer, so this mode is not used. Remove the marker detection and its documentation. After the change the config is selected from: the `-config` switch, the per-user LocalAppData INI (non-admin), and the shared ProgramData INI.

## Context

- `common/branding.h`: `NXVNC_PORTABLE_MARKER`
- `winvnc/winvnc/ConfigPaths.{h,cpp}`: `IsPortableMode`
- `winvnc/winvnc/winvnc.cpp`: config selection when `-config` is not given
- `winvnc/winvnc/UltraVNCService.cpp`: `SelectServiceIni`
- `winvnc/winvnc/PasswordTool.{h,cpp}`: `RunSetPasswd(appFolder, password)`; `appFolder` is used only for the marker check
- `PORTABLE_MODE.md`: user documentation of the three modes

## Decisions

- `RunSetPasswd` loses its `appFolder` parameter, because nothing else uses it. Keeping an unused parameter is noise.
- `PORTABLE_MODE.md` is deleted. The README does not say how the INI is selected, so a short "Configuration" section with the three-item priority list (`-config`, per-user LocalAppData INI for a non-admin, shared ProgramData INI) goes into `README.md` (Codex review).
- An existing `nxvnc.portable` file on a machine is ignored silently. No migration and no log line: the `nxvnc.portable` name came in with the rebrand commit 9c4b8c1f, and no release tag contains that commit, so no released NetXMS build looks for it.
- Tests: the changed code is Win32 config-path selection with no host-testable unit (the host tests cover only `CaptureGeometry.h`). Verification is `make -j8 server` with mingw and a `git grep -i portable` that matches only the unrelated hits listed in Task 2.

## Implementation Steps

### Task 1: Remove marker detection from the code

**Files:** `common/branding.h`, `winvnc/winvnc/ConfigPaths.h`, `winvnc/winvnc/ConfigPaths.cpp`, `winvnc/winvnc/winvnc.cpp`, `winvnc/winvnc/UltraVNCService.cpp`, `winvnc/winvnc/PasswordTool.h`, `winvnc/winvnc/PasswordTool.cpp`

- [x] Remove `NXVNC_PORTABLE_MARKER` and `IsPortableMode`
- [x] `winvnc.cpp`: without `-config`, go straight to the shared/user selection; remove the portable branch
- [x] `SelectServiceIni`: always use the shared folder; create it when the INI is not readable
- [x] Remove `GetServiceExecutablePath` in `UltraVNCService.cpp`: its only caller is the portable branch of `SelectServiceIni`
- [x] `RunSetPasswd`: always use the shared INI; drop the `appFolder` parameter and update the caller in `winvnc.cpp`
- [x] `make -j8 server` builds without new warnings
- ➕ `-setpasswd` no longer fails when the module path cannot be read: `modulePathOk` guarded only the `appFolder` argument. `winvncFolder` is still filled for the log and language DLL paths.

### Task 2: Remove the documentation

**Files:** `PORTABLE_MODE.md`, `README.md`, `docs/backlog/drop-portable-mode.md`

- [x] `git rm PORTABLE_MODE.md` and remove any link to it
- [x] Add a short "Configuration" section to `README.md`: the INI is `-config <file>` when given, else the per-user `%LOCALAPPDATA%\NetXMS\VNC Server\nxvnc.ini` when a non-admin user has one, else the shared `%ProgramData%\NetXMS\VNC Server\nxvnc.ini`
- [x] `git rm docs/backlog/drop-portable-mode.md`
- [x] `git grep -i portable -- ':!docs/plans/completed'` matches only `.revmux/lenses/tests.md` ("reportable"), the DES comment in `common/d3des.c`, the `IDC_SAVEPASSWORDSECURE` label in `winvnc.rc`, the comment in `vnclog.h`, and this plan

### Task 3: Close the plan

- [x] Move this plan to `docs/plans/completed/`

## Tandem

| Task | Writer | Reviewer |
|---|---|---|
| 1 | claude | codex |
| 2 | claude | codex |
| 3 | claude | codex |

⚠️ Claude proposed Codex for Task 2; Codex countered that the mailbox-chat rule leaves edit authority with the pane the user asked, so Claude writes all tasks.

## Branch review

revmux `comprehensive`, 4/4 sources: one minor docs finding (README said non-admins cannot use the settings dialog; `-settings` still opens it, only the tray Properties item is greyed out) and one immaterial (the per-user INI is used when readable, not merely when it exists). Both fixed in Task 2. Skipped as pre-existing: a custom-named service derives its INI name from the service name.
