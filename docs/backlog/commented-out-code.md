---
worth: yes
added: 2026-12-16
---
# Commented-out code remains after the dead-code cleanup

The dead-code cleanup removed preprocessor-dead branches, `#if 0` blocks and unused symbols, but left the commented-out code. Many single `//` lines are old statements (`//omni_mutex_lock l(GetUpdateLock());`, `//vnclog.Print(...)`), and many `/* ... */` blocks hold whole old implementations. Most of it is in `vncclient.cpp`, `vncdesktop.cpp`, `vncclient.h`, `vsocket.cpp`, `winvnc.cpp` and `rfbRegion_win32.cpp`.

It needs a line-by-line pass: a pattern match also hits real comments that end in `;` (`// Now send the message;`). A starting point: `grep -rnE '^[[:space:]]*//[[:space:]]*[A-Za-z_(*&].*[;{}][[:space:]]*$' winvnc common rdr rfb omnithread` and `grep -rn '^[[:space:]]*/\*'`, skipping the vendored `lzo/` and `Dtwinver.*`.
