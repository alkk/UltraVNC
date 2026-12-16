---
worth: maybe
where: winvnc/winvnc/vncdesktop.cpp vncDesktop::vncDesktop
added: 2026-12-16
---
# vncDesktop creates events with generic global names

`vncDesktop::vncDesktop()` creates its trigger events with the names `timer`, `user2`, `quit` and `restart`. Only the local handles use these events. Because the events have names, any other process in the same session that uses the same names opens the same kernel objects and can signal them. Pass NULL for the names.

Codex found this in its design review of the rebrand.
