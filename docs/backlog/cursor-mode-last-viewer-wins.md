---
worth: later
where: winvnc/winvnc/vncdesktopthread.cpp
added: 2026-12-15
---
# The last viewer's cursor negotiation sets the cursor mode for all viewers

A viewer that negotiates RichCursor sets the server-wide `m_fXRichCursor`, and the desktop thread then stops drawing the software cursor into the shared image. An earlier viewer without RichCursor loses its pointer, and a disconnect does not compute the flag again. This predates the DXGI branch; the new cursor composition still depends on the flag.

A fix derives the shared cursor mode from all connected viewers and computes it again on each negotiation and disconnect, or draws the cursor per viewer.
