---
worth: later
where: winvnc/winvnc/LayeredWindows.cpp
added: 2026-12-14
---
# blank-screen paint may draw on mirror-driver pseudo-monitors

`PaintBlankLayout` enumerates with `EnumDisplayMonitors(NULL, NULL, ...)` and draws a logo/text block per
monitor. Microsoft documents that the enumeration can include mirroring pseudo-monitors, so on Windows 7
with UltraVNC's mirror driver attached an extra block could appear centred across the physical displays.
Not seen in practice. Surfaced by the revmux round on the blank-screen-logo-text branch.

Unknown that settles it: whether anyone runs the configurable blank screen on Windows 7 with the mirror
driver (the kiosk targets Windows 10 19041+ with Desktop Duplication). The fix would skip monitors whose
device has `DISPLAY_DEVICE_MIRRORING_DRIVER`, via `GetMonitorInfo` + `EnumDisplayDevices`, as
`vncMultiMonitor.cpp` already does for capture.
