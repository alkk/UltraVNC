---
worth: yes
where: winvnc/winvnc/vncEncodeUltra.cpp
added: 2026-12-16
---
# Ultra encoder queueing can no longer run

`vncEncodeUltra::EncodeOneRect` sets `m_queueEnable = false` on every call since the DSM plugin loader was removed, so the `if (m_queueEnable)` branches never run. With them go the only callers of `AddToQueu`, the only writer of `m_Queuebuffer`/`m_nNbRects`, so `SendUltrarects` (still called from `LastRect`) always finds an empty queue. `AddToQueu2` has no callers at all. The constructor still allocates `m_Queuebuffer` and `m_QueueCompressedbuffer` for every Ultra encoder.

The repo-cleanup plan chose `m_queueEnable = false` as the minimal behaviour-preserving change; removing the queue machinery (`AddToQueu`, `AddToQueu2`, `SendUltrarects`, the two buffers, `m_queueEnable`) is a separate cleanup. Found by the revmux round over the repo cleanup.
