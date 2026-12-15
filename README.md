<!--
// This file is part of UltraVNC
// https://github.com/ultravnc/UltraVNC
// https://uvnc.com/
//
// SPDX-License-Identifier: GPL-3.0-or-later
//
// SPDX-FileCopyrightText: Copyright (C) 2002-2026 UltraVNC Team Members. All Rights Reserved.
//
-->

# UltraVNC Server (Raden)

Raden is a server-only fork of UltraVNC that builds x64 binaries for Windows 10 and Windows 11. Connect from a separate RFB-compatible VNC viewer. The default RFB port is TCP 5900. [Upstream UltraVNC](https://github.com/ultravnc/UltraVNC)

## Build and test

Build from the repository root with GNU Make and MinGW-w64. On macOS, install the cross-compiler and build tools with `brew install mingw-w64 cmake nasm`. On Windows, install the build tools from an MSYS2 UCRT64 shell.

```sh
pacman -S make git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-nasm
```

- `make` downloads and builds the static dependencies and produces `winvnc.exe`, `setpasswd.exe`, and `setcad.exe` in `build/mingw64/`.
- `make test` builds and runs the capture geometry tests with the build host's C++17 compiler.
- `make clipboard-test` builds `tests/clipboard.exe`. Run it on Windows to check the extended clipboard wire format.

## Build the installer

On Windows, run `make installer` from the MSYS2 UCRT64 shell with Inno Setup 6 installed. The setup executable is written to `installer/setupfile/`. Set `ISCC` if the compiler is installed at a custom path. The default signing command is `C:\signtool\signtool.cmd`. Use `make installer SIGNTOOL=` to build an unsigned installer.

The installer registers the `uvnc_service` Windows service. To supply an initial configuration, blank-screen logo, or blank-screen text file, place `ultravnc.ini`, `logo.png`, or `blank.txt` in `installer/raden/` before building. Setup preserves existing copies in `%ProgramData%\UltraVNC`.

## Upgrade from MS-Logon

If your old `ultravnc.ini` has `MSLogonRequired=1`, set a VNC password and `AuthRequired=1` before upgrading. The server now ignores the MS-Logon settings and uses VNC password authentication. With `AuthRequired=0` and no VNC password, it offers unauthenticated RFB connections.

## License

UltraVNC is distributed under the GNU General Public License, version 3 or later. [License](LICENSE)
