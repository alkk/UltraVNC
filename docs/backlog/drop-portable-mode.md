---
worth: yes
where: winvnc/winvnc/winvnc.cpp, winvnc/winvnc/UltraVNCService.cpp, PORTABLE_MODE.md
added: 2026-12-16
---
# Drop portable mode

The server and the service both look for a marker file (`ultravnc.portable`) next to the exe. When they find it, they read the INI from the install folder and not from ProgramData. The NetXMS VNC Server is installed only as a service from the installer, so this mode is not used. Remove the marker detection in both places and delete `PORTABLE_MODE.md`. Only the `-config` switch, the user config and the shared config remain.

This was decided during the rebranding brainstorm. It is out of scope for the rebrand, so the rebrand keeps the marker but renames it.
