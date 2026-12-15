---
worth: later
where: winvnc/winvnc/vncdesktopsink.cpp
added: 2026-12-15
---
# Input filter hooks run on a thread that can wait on the update lock

`DisableLocalInputs` is now enforced only by the `WH_KEYBOARD_LL`/`WH_MOUSE_LL` filters that the sink window thread installs. The same thread takes `m_update_lock` in `WM_DRAWCLIPBOARD`, and the desktop thread can hold that lock for up to about a second (`handle_display_change` sleeps 1 s; `FastDetectChanges` can sleep up to 1 s). If another application changes the clipboard then, the hook callbacks can miss `LowLevelHooksTimeout`, and Windows 7 and later silently removes a timed-out hook. `SetInputFilters(true)` does not reinstall it, because the handles are still set, so local input works while the server reports it as disabled.

Found by the revmux review of the in-process DXGI capture branch; not confirmed on Windows. A fix installs the filters on a dedicated thread on the sink's desktop that only pumps messages and takes no lock. Check: disable local input, then copy text in a local application while the viewer switches monitors.
