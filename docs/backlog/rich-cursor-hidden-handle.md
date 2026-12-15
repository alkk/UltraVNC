---
worth: later
where: winvnc/winvnc/vncdesktop.cpp
added: 2026-12-15
---
# A hidden cursor leaves the old rich-cursor shape with the viewers

When an application hides the cursor, `vncDesktop::TakeCursorSnapshot` clears `m_cursorpos` but keeps `m_hcursor`. The shape check in the desktop thread then sees no change, and a forced shape resend sends the same handle. A rich-cursor viewer keeps showing the old pointer while the local cursor is hidden. A stationary hide had the same result on main.

Found by the revmux review of the in-process DXGI capture branch. A fix clears the published handle when the hidden state is confirmed and sends an empty cursor shape to the rich-cursor viewers.
