---
worth: later
where: winvnc/winvnc/vncclient.cpp
added: 2026-12-15
---
# Rectangle counts use unscaled sizes while the encoders use scaled sizes

At server-side scale 2, `vncClient::SendUpdate` counts the coded rectangles of a changed rectangle at its unscaled size, and `SendRectangle` then encodes it scaled. With CoRRE, the header can announce four rectangles while the encoder sends one, and the viewer then reads the next message as rectangle data. The cached-to-normal fallback has the same mismatch. This predates the DXGI branch.

A fix uses the same viewer-coordinate rectangle for `GetNumCodedRects` and `EncodeRect` in both paths.
