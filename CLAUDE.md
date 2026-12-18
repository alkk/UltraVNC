# NetXMS VNC Server

## Project rules

- The public home is `github.com/netxms/vnc-server`. Use it for product links (About box, tray menu, README) and as the issue tracker.
- MinGW-w64 is the only supported compiler. Do not report a missing MSVC, vcxproj or CMake-MSVC check as an open risk.
- Only x64 is built today, but keep the 32-bit code (`#ifndef _X64`, `#if !defined(_WIN64)`) in cleanups. It may be needed later. MSVC-only code (`_MSC_VER`, `#pragma comment`) can go.

## Build and verify

- `make -j8 all` builds both programs. `make server` builds only `nxvnc.exe`, not `nxvnc-settings.exe`.
- The Makefile compiles with `-w`. To see warnings, run the compile line for the changed file again with `-Wall -Wextra -fsyntax-only` and without `-w`.
- `make test` runs on the build host and covers only capture geometry, host rules and the file transfer refusal. Check UI changes on a Windows machine.

## Settings app

- `nxvnc-settings.exe` is a separate elevated app. It shares `SettingsManager` with the server. The server's SYSTEM worker has no settings UI.
- To add a setting: control in `nxvnc-settings.rc`, `DlgInitDialog` (show), `collectTab` (read), `SettingsManager` load and `writeSettings`. A new page also goes in `PageTemplates`.
- `save()` edits a copy of the INI, so keys without a control survive. A key missing from `writeSettings` is never saved, and nothing reports it.
- "Restart the service" replaces the worker process and disconnects all viewers. Do not trigger it without an explicit user choice.
- Use `FONT 8, "MS Shell Dlg"` with `DS_SETFONT | DS_FIXEDSYS` in every dialog. With another font, the pages do not match the property sheet frame.
- Add controls to the sheet frame from a posted message. A checkbox added in `PSCB_INITIALIZED` did not show.
- The app is ANSI. Create a text field that must hold any script with `CreateWindowExW`.

## Defensive programming

- The server must be robust, above all the code that reads from the network. Treat everything a client sends as hostile.
- The settings app is a tool for admins. Write it for realistic input: a typical blank-screen text is "maintenance in progress" in a couple of languages. Do not add code for absurd input, such as 6,000 pasted characters or a huge logo.
- Ordinary correctness still applies to the settings app: no writes the admin did not ask for, and no data loss on a normal edit.
- When a reviewer reports a settings-app failure that needs absurd input, decline it and say why.
