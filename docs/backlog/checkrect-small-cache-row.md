---
worth: later
where: winvnc/winvnc/vncbuffer.cpp
added: 2026-12-15
---
# Small-rectangle check with cache compares the wrong cache row

In `vncBuffer::CheckRect` with the rectangle cache on, the `fSmallRect` branch moves `y_n_ptr` and `y_o_ptr` to the first changed row but leaves `y_c_ptr` at the top row. A narrow rectangle whose first change is below its top row can then report a cache hit for the wrong row, and the viewer restores a wrong pixel while the back buffer holds the right one. This predates the DXGI branch; its small exact dirty rectangles make it more likely.

A fix moves `y_c_ptr` by the same row offset as the other two pointers.
