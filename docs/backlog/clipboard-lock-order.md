---
worth: later
where: winvnc/winvnc/vncserver.cpp
added: 2026-12-15
---
# Clipboard forwarding takes the client-list lock before the update lock

With two viewers, a clipboard message from one reaches `vncServer::UpdateLocalClipTextEx`, which takes `m_clientsLock` and calls the other client's `UpdateClipTextEx`, which takes the desktop update lock. The desktop thread takes the update lock first and then `m_clientsLock` in `UpdateWanted`. The two threads can deadlock. This lock order inversion predates the DXGI branch.

A fix takes the update lock before the client-list forwarding, in the order the desktop thread uses.
