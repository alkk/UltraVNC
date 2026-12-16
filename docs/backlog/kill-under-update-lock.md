---
worth: later
where: winvnc/winvnc/vncclient.cpp
added: 2026-12-16
---
# Client teardown while holding the update lock can deadlock with text chat

`vncClient::Kill` calls `TextChat::KillDialog`, which sends `IDCANCEL` to the chat thread and waits for it with `INFINITE`; the chat dialog's close handler calls `SendTextChatRequest`, which takes the client's update lock. A caller that holds the update lock and calls `Kill()` while a chat window is open therefore deadlocks. The repo cleanup fixed the reachable case (failed sends in `SendRFBMsg`/`SendRFBMsgQueue` now only close the socket).

Still open: `vncClient::TriggerUpdateThread` (its comment says callers hold the update lock) calls `Kill()` when the update thread cannot be created, and `vncServer` calls `client->Kill()` from several places (`grep -n 'Kill()' winvnc/winvnc/vncserver.cpp`) whose lock state was not checked. Unknown that settles the value: whether any of those `vncServer` callers can hold a client's update lock; if none can, only the thread-creation failure remains and this is a `no`.
