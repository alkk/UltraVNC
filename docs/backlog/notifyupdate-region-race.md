---
worth: later
where: winvnc/winvnc/vncclient.cpp
added: 2026-12-15
---
# Update requests change the request region without the update lock

The socket thread calls `vncClient::NotifyUpdate` without `GetUpdateLock`. Its union into `m_incr_rgn` can land between the update thread's copy of the region and its clear, and a pipelined request for another area is then lost. The update thread also merges `clipregion` before it takes the lock. This predates the DXGI branch.

A fix serializes the region and tracker changes in `NotifyUpdate` with the update thread, under the same lock.
