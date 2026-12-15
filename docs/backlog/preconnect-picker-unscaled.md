---
worth: later
where: winvnc/winvnc/vncdesktopthread.cpp
added: 2026-12-15
---
# The session picker skips the scaled buffer

With server-side scaling or the grey palette, `WriteMessageOnScreenPreConnect` writes the picker into the main buffer, but the PreConnect pass does not run `GrabRegion`, so `CheckRect` compares the empty scaled buffer and the viewer gets a black picker. This predates the DXGI branch, which only made the picker reach Raw viewers too.

A fix runs the picker's region through `GrabRegion` after drawing it, before the check.
