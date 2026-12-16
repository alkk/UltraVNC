---
worth: yes
where: winvnc/winvnc/vncserver.cpp
added: 2026-12-16
---
# A new RFB port takes effect only after a restart

With incoming connections on and the server listening on 5900, choosing Manual, entering 5901 and pressing Apply saves `PortNumber=5901` and sets `m_port`, but `vncServer::SetPort` calls `EnableConnections(SockConnected())`, and `EnableConnections(TRUE)` only creates a listener when `m_socketConn` is null. The old listener stays on 5900 until the server restarts. A second Apply with the same port skips the change branch entirely.

The same was true of the old two-port `SetPorts`; the repo cleanup kept it. A fix recreates the listening socket when the port changes on a running server, keeps the connected clients, and reports a failed bind.
