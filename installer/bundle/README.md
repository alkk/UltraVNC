# Installer bundle

Put site-specific files here before running `make installer`. To build with a different directory, use `make installer BUNDLE='C:\path with spaces\site'` from the MSYS2 UCRT64 shell.

| File | Purpose |
| --- | --- |
| `nxvnc.ini` | Initial server settings. Use `[admin]` for server options and `[nxvnc]` for VNC password records. |
| `logo.png` | Blank-screen logo. Set `BlankLogo=logo.png` in `[admin]`. |
| `blank.txt` | UTF-8 blank-screen text. Set `BlankTextFile=blank.txt` in `[admin]`. |

Each file is optional. Setup copies it to `%ProgramData%\NetXMS\VNC Server` only when the destination file is absent. Uninstall keeps these files.
