---
worth: later
where: winvnc/winvnc/vncencodemgr.h, winvnc/winvnc/vncbuffer.cpp
added: 2026-12-15
---
# Client encoding setup resets the shared buffer without the update lock

`vncServer::Authenticated` calls `client->SetBuffer` with `m_clientsLock` held. That call goes
through `vncEncodeMgr::CheckBuffer` and `SetEncoding` to `vncBuffer::ClearBack`, which rebinds
`m_mainbuff`, blacks the shared back buffer and calls `UpdateFullScreen`. It does not take the desktop
`m_update_lock`, so it races with the desktop thread's `GrabRegion`/`CheckRegion`. It also forces a
full resend to every connected viewer when one viewer joins or changes its encoding.

Found during the design review for in-process DXGI capture. That design does not change this path.
A fix requests a full update only for the client that changed, instead of resetting the shared back
buffer. Taking `m_update_lock` inside that path would invert the lock order that
`vncServer::UpdateWanted` and the clipboard handler use.
