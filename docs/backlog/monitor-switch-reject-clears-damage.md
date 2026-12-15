---
worth: later
where: winvnc/winvnc/vncdesktopthread.cpp
added: 2026-12-15
---
# A rejected monitor switch drops pending viewer damage

`handle_display_change` calls `Clear_Update_Tracker` before it decides that a monitor switch must be rejected (no viewer supports a size change). The bitmap and the back buffer stay, so changes that were queued but not yet sent are lost, and the next check compares against an already updated back buffer. A later incremental request for that area can show stale pixels until the area changes again. The early clearing predates the DXGI branch, which only rewrote the rejection path.

A fix decides about the restart before it clears any tracker, and keeps pending updates when only a selection change is rejected.
