---
worth: later
where: winvnc/winvnc/LayeredWindows.cpp
added: 2026-12-14
---
# "blank off" can miss a black window that is still being created

`SetBlankMonitor` starts `BlackWindow` on a new thread and returns; "off" closes the window by
`FindWindow("blackscreen")` + `WM_CLOSE`. An "off" that arrives between `CreateThread` and the window's
`CreateWindowEx` finds nothing, and the window then stays up with the active flag cleared. Predates the
blank-screen-logo-text branch, which moved the logo decode after window creation so it does not widen the gap.

Unknown that settles it: whether a viewer can produce on/off that fast in practice. A fix needs a
generation counter or lock shared by `SetBlankMonitor` and `BlackWindow`, so the thread exits instead of
creating a window that was already cancelled.
