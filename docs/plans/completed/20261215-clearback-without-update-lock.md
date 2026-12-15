# Client encoding setup no longer resets the shared back buffer

Backlog item: `docs/backlog/clearback-without-update-lock.md` (removed by Task 1)

## Overview

`vncEncodeMgr::SetEncoding` calls `vncBuffer::ClearBack` every time a client gets a new encoder. `ClearBack` changes state that all clients share: it rebinds `m_mainbuff` (and frees it in slow-blit mode), fills the back buffer with a pattern, invalidates all windows, sleeps 100 ms and triggers a full-screen check. Two of the three callers run on a client thread:

- `vncServer::Authenticated` → `vncClient::SetBuffer` → `vncEncodeMgr::SetBuffer` → `CheckBuffer` → `SetEncoding(rfbEncodingRaw, FALSE)`, with `m_clientsLock` held and without the desktop `m_update_lock`. This reset races with the desktop thread's `GrabRegion`/`CheckRegion`, which read and write the same buffers under `m_update_lock`.
- the `rfbSetEncodings` handler in `vncClientThread::run` → `SetEncoding(enc, FALSE)`. It holds `vncClient::GetUpdateLock`, which is the desktop `m_update_lock` (through `vncEncodeMgr::GetUpdateLock`), so it does not race.

Both send the full screen again to every viewer when one viewer joins or changes its encoding.

The third caller, `vncClient::SetNewSWSize(…, TRUE)` → `SetEncoding(0, TRUE)`, runs on the desktop thread inside the `m_update_lock` scope of the display-change block (`vncdesktopthread.cpp`, the block that ends with `// end lock`). In practice only the capture-backed monitor-change branch passes TRUE: the screen-size branch clears `monitor_changed` before it passes it. `SetEncoding(0, TRUE)` also returns early when the client already uses Raw (encoding 0). There the reset is safe and wanted, because the screen geometry changed.

The fix: `SetEncoding` calls `ClearBack` only on the `reinitialize` path. A client that joins or changes its encoding no longer touches the shared buffer. In place of the pattern fill, a full-screen request makes the desktop thread compare the next pass at full accuracy.

## Decisions

- **No lock is added.** Taking `m_update_lock` in `Authenticated`, where `m_clientsLock` is already held, would invert the lock order that `vncServer::UpdateWanted` (desktop `m_update_lock` → `m_clientsLock`) and the clipboard handler use. The client paths do not need the reset, so they drop it.
- **No forced full update for the client in place of the reset.** The backlog item suggested that the changed client requests a full update for itself. This plan does not add one, because every case already gets it:
  - A joining client gets the full screen in its own tracker after the init handshake (`m_update_tracker.add_changed(m_ScaledScreen)` in `vncClientThread::run`, "RealVNC 336"). Its first `FramebufferUpdateRequest` is non-incremental, and `NotifyUpdate` then also calls `UpdateFullScreen`, which makes the desktop thread check the whole screen against the back buffer. Content that went stale while no viewer wanted updates is found by that check.
  - After a format or encoding change, the UltraVNC viewer always sends a non-incremental request (`ClientConnection.cpp`, `if (true)` before `Internal_SendFullFramebufferUpdateRequest`).
  - RFB does not require the server to resend after `SetEncodings`. The pixels a viewer holds stay correct with the new encoding. Only lossy areas keep their old quality until they change.
- **A full-screen request gets one full-accuracy compare (from the Codex plan review).** The back buffer that the joining client is sent from can be stale: with the other viewer dormant, no pass ran. Event 4 (`UpdateFullScreen`) only adds the clip rect to `rgncache`, and the accuracy divisor is 4 or 8 in `do_polling` (and 2 or 4 in the driver branch with Turbo), so `CheckRect` compares only part of each block row. A small stale change can then survive the scan. The old `BlackBack` pattern made every block compare dirty, so the reset hid this. The fix, a pending flag on `vncDesktopThread`:
  - the `WAIT_OBJECT_0+4` case sets it
  - it makes the pass eligible by itself: the gate becomes `UpdateWanted() || !initialupdate || <pending>`. Relying on the client's next request is not enough: the first incremental request also adds the full screen to the tracker (`m_firstExtDesktopIncremental` starts true for every client), so `UpdateWanted` can stay false, and the sender waits for `initialCapture_done` before it sends.
  - while it is set, `SetAccuracy(1)` is called immediately before `CheckRegion`, after whatever `do_polling` or the driver branch chose. Setting it in `do_polling` alone is bypassed when `Handle_Ringbuffer` returns early, when `s_moved` skips polling, and in the driver branch with Turbo.
  - it is cleared after that `CheckRegion`, but only when the pass had no CopyRect region. The CopyRect region is subtracted from `checkrgn` and put back into `rgncache` for the next pass, so with a CopyRect the flag stays set for one more pass.
  - only the changed blocks go to the viewers, so the other viewers get no full resend.
- **`ClearCache` in `SetEncoding` stays.** It has its own `m_cacheLock`, and the cache encoding is disabled when more than one client is connected (`DisableCacheForAllClients`). The viewer reinitialises its cache after `SetFormatAndEncodings`, so the server side must scramble its copy too.
- **Both `vncBuffer::SetScale` callers hold the desktop lock.** `SetScale` changes the shared buffers from a client thread, but the `rfbSetScale` handler and the default scale at init both hold `vncClient::GetUpdateLock`, which is the desktop `m_update_lock`.
  - ⚠️ The first version of this plan filed it as a backlog item; the Codex review of the revmux fixes showed that the lock it held is the desktop lock, so the item was dropped.

## Non-obvious facts from discovery

- `SetEncoding(enc, FALSE)` returns early when `enc` is the current encoding and an encoder exists. So before this change the reset ran only on a real encoder change, not on a quality-level change.
- `vncBuffer::SetDesktop` (from `vncDesktop::Init`) already binds `m_mainbuff` through `CheckBuffer` before the first `SetBuffer`, and `GrabMouse`/the grab path rebind it through `FastCheckMainbuffer`. The client paths do not need the rebind that `ClearBack` does.
- The in-process DXGI capture plan (`docs/plans/20261215-inprocess-dxgi-capture.md`) later removes the `m_videodriverused` branch inside `ClearBack`. This change keeps `ClearBack` as it is and only changes when it is called, so the two do not conflict.

## Verification

winvnc has no unit test harness, and the `tests/` scripts build viewer code with MSBuild on Windows. The task is gated by `make server` (the mingw cross-build from macOS) that builds and links. Behaviour is verified by hand on Windows (see Post-Completion).

## Tandem

| Task | Writer | Reviewer |
|---|---|---|
| 1 | claude | codex |
| 2 | claude | codex |

## Implementation Steps

### Task 1: Reset the shared buffer only on desktop reinitialisation

Files: `winvnc/winvnc/vncencodemgr.h`, `winvnc/winvnc/vncbuffer.h`, `winvnc/winvnc/vncdesktopthread.h`, `winvnc/winvnc/vncdesktopthread.cpp`, `docs/backlog/clearback-without-update-lock.md` (removed)

- [x] in `vncEncodeMgr::SetEncoding`, call `m_buffer->ClearBack()` only when `reinitialize` is TRUE; `ClearCache`, `SetBufferOffset` and the final `CheckBuffer` stay as they are
- [x] `vncDesktopThread` gets a pending full-accuracy flag (see Decisions): the `WAIT_OBJECT_0+4` case sets it; it makes the pass eligible next to `UpdateWanted()` and `!initialupdate`; while it is set, `SetAccuracy(1)` is called immediately before `CheckRegion`; it is cleared after that `CheckRegion` when the pass had no CopyRect region
- [x] ~~add a backlog item for a `SetScale` race~~ dropped: both callers hold the desktop lock (see Decisions)
- [x] `git rm docs/backlog/clearback-without-update-lock.md`
- [x] `make server` builds and links
- ➕ the Ultra2 2 s full-frame timer runs only when `UpdateWanted() || !initialupdate` (from the Codex task review): a pass that runs only for the pending flag must not mark every block dirty for every viewer
- ➕ from the revmux review: a joining viewer's update thread can take its first update before `initialCapture_done` and then sleep on an empty tracker; a static screen never woke it (the old `ClearBack` did). `vncServer::initialCapture_done` now takes `m_clientsLock` and calls `vncClient::InitialCaptureDone`, which sets the flag under `GetUpdateLock` (the desktop `m_update_lock`, recursive, already held by the desktop thread) and, the first time, queues `m_incr_rgn` again (the tracker wakes the thread). When the update thread does not send, it puts its request back into `m_incr_rgn` before it releases the lock, so `InitialCaptureDone` sees it (from the Codex triage)
- ➕ `vncBuffer::GetAccuracy` is added, so the pending check restores the divisor that was set before it (from the Codex plan approval: an ordinary hook pass can skip resetting it, at the `Handle_Ringbuffer` early return or when `s_moved` skips polling)

### Task 2: Close the plan

- [x] move this plan to `docs/plans/completed/`

## Post-Completion

Manual checks on Windows, with two viewers:

- connect viewer A, then viewer B: B shows the full screen; A does not get a full-screen resend (watch A's traffic or the update log)
- change the encoding in viewer B (for example Tight to ZRLE): B redraws fully, A does not
- change the resolution with both viewers connected: both redraw correctly
- switch monitors in capture-backed mode with both viewers on a non-Raw encoder: both redraw correctly (this is the `reinitialize` path that still calls `ClearBack`)
- hooks on, the driver and polling off: viewer A minimised (no updates wanted), a small isolated change on screen (for example a clock digit), then viewer B connects: B shows the change after its first incremental update
