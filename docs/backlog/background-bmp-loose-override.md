---
worth: yes
where: winvnc/winvnc/LayeredWindows.cpp
added: 2026-12-16
---
# Blank-screen logo still loads a loose background.bmp

`LayeredWindows::DoGetBkGndBitmap2` loads `background.bmp` from the exe folder before it falls back to the embedded `IDB_LOGO64`. The rebrand removed the other loose-file overrides (`icon1.ico`/`icon2.ico` for the tray, `mylogo.bmp` for the accept dialog), so that customization goes through the installer bundle only, but this one was outside the plan. Drop the file load and always use the resource, or the configured `[admin] BlankLogo`. Found while doing the rebrand (Task 4).
