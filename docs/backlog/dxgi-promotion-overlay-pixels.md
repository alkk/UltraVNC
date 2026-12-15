---
worth: later
where: winvnc/winvnc/DxgiSource.cpp
added: 2026-12-15
---
# A promoted DXGI candidate can keep GDI's pixels for overlay content

When GDI retries DXGI, the candidate `DxgiSource` releases each observed frame without reading it back. After promotion, the first live commit fills the whole area with `BitBlt`, and later frames add only their dirty and move rectangles. Content that `BitBlt` cannot read but Desktop Duplication can (an overlay or independent-flip fullscreen surface) therefore stays black or stale after the switch back to DXGI, until that area changes. GDI fallback shows the same content the same way.

Found by the second revmux round of the in-process DXGI capture branch; not confirmed on Windows. Replaying only the candidate's seed frame would put an older image over newer GDI pixels, so a fix reads back every observed frame into the staging texture while the candidate lives, and copies the whole image after the fill when the pointer is confirmed. Check: pause fullscreen video, go through GDI fallback and DXGI promotion, and compare before anything changes.
