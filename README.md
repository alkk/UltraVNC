# NetXMS VNC Server

NetXMS VNC Server is a VNC server for Windows 10 and Windows 11 (x64). It is based on [UltraVNC](https://github.com/ultravnc/UltraVNC) and contains only the server. Connect to it with an RFB-compatible VNC viewer. The default RFB port is TCP 5900.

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

The installer registers the `uvnc_service` Windows service. To supply an initial configuration, blank-screen logo, or blank-screen text file, put `ultravnc.ini`, `logo.png`, or `blank.txt` in `installer/raden/` before you build. Setup keeps existing copies in `%ProgramData%\UltraVNC`.

## License

NetXMS VNC Server is distributed under the GNU General Public License, version 3 or later, the same as UltraVNC. [License](LICENSE)
