---
worth: later
where: winvnc/winvnc/vncdesktopthread.cpp
added: 2026-12-15
---
# One resize-capable viewer allows a resize that freezes the others

`AnyClientSupportsResize` allows a monitor switch of a different size when any viewer supports NewFBSize. `vncServer::SetNewSWSize` skips the viewers that do not, their encoders keep the old size, and the size check in `vncClient` then blocks all their updates: they stay connected with a frozen image. The earlier resize path had the same mixed-viewer defect; the monitor selection model now reaches it more often.

A fix requires every connected viewer to support a voluntary switch that changes the size, or disconnects or rescales the viewers that cannot.
