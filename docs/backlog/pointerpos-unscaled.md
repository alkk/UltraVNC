---
worth: later
where: winvnc/winvnc/vncclient.cpp
added: 2026-12-15
---
# PointerPos is sent in unscaled coordinates

`vncClient::SendCursorPosUpdate` sends `m_cursor_pos` as it is. `UpdateMouse` fills it from
`GetCursorPos` minus the screen offset, without a division by the server-side scale. So with scale 2,
a viewer that uses the PointerPos pseudo-encoding draws the cursor at twice its position.
`UpdateMouse` also reads `GetCursorPos` twice.

Found during the plan review for in-process DXGI capture. That plan does not change this path.
A fix converts the position to viewer coordinates once, from a single cursor snapshot.
Check with a viewer at scale 2 on a secondary monitor.
