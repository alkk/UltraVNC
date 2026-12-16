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

For unattended installation, run the setup executable with `/VERYSILENT /SUPPRESSMSGBOXES`. Use `/setpasswd=<password>` to supply a full-access password of 1–8 printable ASCII characters. A password cannot start with a hyphen, contain a double quote, or end with a backslash. With `/setpasswd` omitted or empty, a clean install has no password. Existing passwords and passwords in a bundled INI are kept.

Setup copies the bundled settings before running `nxvnc.exe -setpasswd` when a password is supplied. It then runs `nxvnc.exe -softwarecad`, configures the firewall, and runs `nxvnc.exe -install`. If writing the requested password fails, setup returns a nonzero exit code and skips service installation and startup. On an upgrade, the existing service stays disabled after a failed password write.

## Configuration

`nxvnc.exe` selects its settings file in this order:

1. The file given with `-config <file>`.
2. For a user without administrator rights, `%LOCALAPPDATA%\NetXMS\VNC Server\nxvnc.ini` when it is readable.
3. `%ProgramData%\NetXMS\VNC Server\nxvnc.ini`. The service and administrators use this file. Setup can copy a bundled INI or create one when writing a requested password. An administrator can change settings in the Properties dialog. Other users can only read it, and the Properties item in the tray menu is greyed out for them.

These `[admin]` values apply to a clean install and to any keys missing from an existing INI.

| Default | INI keys |
|---|---|
| Listen on loopback only | `LoopbackOnly=1` |
| Allow passwordless connections when no password is configured | `AuthRequired=0` |
| Use TCP port 5900 | `AutoPortSelect=0`, `PortNumber=5900` |
| Disable file transfer | `FileTransferEnabled=0` |
| Request a five-minute idle-input timeout from compatible viewers | `IdleInputTimeout=300` |

When a full-control viewer connects, the server blanks the screen and blocks local keyboard and mouse input until that viewer disconnects or re-enables local input (`BlankOnConnect=1` in `[admin]`). This takes effect only with `BlankMonitorEnabled=1`. With `BlankInputsOnly=1` it blocks local input and does not blank the screen. Set `BlankOnConnect=0` to keep the screen visible. A viewer can still blank it with its toolbar button.

## License

NetXMS VNC Server is distributed under the GNU General Public License, version 3 or later, the same as UltraVNC. [License](LICENSE)
