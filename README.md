# NetXMS VNC Server

NetXMS VNC Server is a VNC server for Windows 10 and Windows 11 (x64). It is based on [UltraVNC](https://github.com/ultravnc/UltraVNC) and contains only the server. Connect to it with an RFB-compatible VNC viewer. The default RFB port is TCP 5900.

## Build and test

Build from the repository root with GNU Make and MinGW-w64. On macOS, install the cross-compiler and build tools with `brew install mingw-w64 cmake nasm`. On Windows, install the build tools from an MSYS2 UCRT64 shell.

```sh
pacman -S make git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-nasm
```

- `make` downloads and builds the static dependencies and produces `nxvnc.exe` in `build/mingw64/`.
- `make test` builds and runs the capture geometry tests with the build host's C++17 compiler.
- `make clipboard-test` builds `tests/clipboard.exe`. Run it on Windows to check the extended clipboard wire format.

## Build the installer

On Windows, run `make installer` from the MSYS2 UCRT64 shell with Inno Setup 6 installed. It writes `nxvnc-<version>-x64-setup.exe` to `installer/setupfile/`. Set `ISCC` if the compiler is installed at a custom path. The default signing command is `C:\signtool\signtool.cmd`. Use `make installer SIGNTOOL=` to build an unsigned installer.

Uninstall any earlier UltraVNC or Raden VNC Server build before installing NetXMS VNC Server so the old service releases TCP port 5900.

Setup installs the `nxvnc` service in `%ProgramFiles%\NetXMS\VNC Server` and keeps shared settings in `%ProgramData%\NetXMS\VNC Server`. Optional site files go in `installer/bundle/`. Use `make installer BUNDLE='C:\path with spaces\site'` to use a different [bundle folder](installer/bundle/README.md).

For unattended installation, run the setup executable with `/VERYSILENT /SUPPRESSMSGBOXES`. Use `/setpasswd=<password>` to supply a full-access password of 1–8 printable ASCII characters. Double quotes, a trailing backslash, and the reserved value `-random` are excluded. If omitted or empty, setup generates a password for each missing slot. Setup runs `nxvnc.exe -softwarecad`, `nxvnc.exe -setpasswd`, and `nxvnc.exe -install` in that order. The first two switches return an exit code when invoked directly.

## Configuration

`nxvnc.exe` selects its settings file in this order:

1. The file given with `-config <file>`.
2. For a user without administrator rights, `%LOCALAPPDATA%\NetXMS\VNC Server\nxvnc.ini` when it is readable.
3. `%ProgramData%\NetXMS\VNC Server\nxvnc.ini`. The service and administrators use this file. Setup creates it with `-setpasswd`, and an administrator can change it in the settings dialog. Other users can only read it, and the Properties item in the tray menu is greyed out for them.

## License

NetXMS VNC Server is distributed under the GNU General Public License, version 3 or later, the same as UltraVNC. [License](LICENSE)
