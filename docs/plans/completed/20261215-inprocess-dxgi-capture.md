# In-process DXGI screen capture for winvnc

## Overview

winvnc captures the screen through the external, binary-only `ddengine64.dll` (DXGI Desktop Duplication behind a shared-memory interface that copies the old mirror driver). Alternatives are the mirror driver, `vnchooks.dll` hooks, and GDI polling. Each path has its own geometry and cursor rules.

After this change, winvnc has one capture design:

- DXGI Desktop Duplication runs inside winvnc, on the desktop thread, as a `CaptureSource`.
- GDI BitBlt polling is the second `CaptureSource`. winvnc uses it when DXGI is not available (RDP session, access denied, repeated loss), and changes back to DXGI when DXGI is available again.

The engines, the hooks, the virtual display and all capture options are removed.

## Decisions

- **Scope: the winvnc server only.** `uvnc_settings`, the viewer and the other tools are not changed. The user drops them separately.
- **Windows 10+, x64, mingw `make` only.** The MSVC, Qt and CMake project files of the server and of vnchooks are deleted, not maintained. Old Windows code in the capture path is removed. The `SC_20` build is not built, so only its ddengine loading code is removed. `winvnc/loadmemory/` stays for the DSM plugin `SC_20` code.
- **DXGI as a grab source on the desktop thread (approach B).** Each pass acquires frames from each duplicated output and copies the dirty and move-destination rectangles into the DIB that `CaptureScreen` fills today. It reports these rectangles as the region that may have changed. `CheckRegion` then finds the real changes.
  - Ruled out: an in-process engine behind the old `ScreenCapture` interface. It keeps the double framebuffer, the `Lock`/`Unlock` protocol and the driver/no-driver split.
  - Ruled out for now: a capture thread that writes into the DIB. Add it only if a measured `Map` stall on the desktop thread requires it.
- **One geometry model: the GDI model.** The DIB is a top-down 32-bpp DIB section with the size of the selected area (one monitor or the virtual bounds). `m_ScreenOffset` is the desktop origin of that area, and `m_SWOffset` is 0. A monitor switch creates the bitmap again. The driver model (a full-desktop DIB with a clip window) is removed.
- **No capture options.** These are removed from `SettingsManager`, `PropertiesDialog` and the resources: `Driver`, `ddEngine`, `Hook`, `TurboMode`, `PollFullScreen`, `PollForeground`, `PollUnderCursor`, `OnlyPollConsole`, `OnlyPollOnEvent`, `autocapt`, `EnableVirtual`. Old ini keys are ignored. The MaxFPS slider is always enabled, because MaxFPS now sets the cadence for both sources.
- **The virtual display feature is removed.** This covers `VirtualDisplay.*`, single-extend mode, `onlyVirtual`, and the ExtDesktopSize announcement, which only offered `SetDesktopSize` through the virtual display. The server still reads `rfbSetDesktopSize` from the socket and ignores it. Real size changes (monitor switch, resolution) are still sent as NewFBSize.
- **Local input blocking stays.** The `WH_KEYBOARD_LL`/`WH_MOUSE_LL` filter hooks move from `vnchooks.dll` into winvnc. They are the fallback when `BlockInput` fails (non-elevated application).
  - The sink window thread owns them. One requested state, `m_bIsInputDisabledByClient || DisableLocalInputs`, is applied when the sink starts, after a desktop restart and on each change. It no longer depends on `m_hookinited` or `WM_HOOKCHANGE`.
  - `EnableWin8Helper` no longer arms the filter hooks. Today it does this in both the vnchooks and the schook branches. The schook DLLs are not shipped by the Raden installer. The non-hook part of the helper stays.
- **GDI scans the full screen on every pass**, also while the mouse moves. The 50 ms gate in `do_polling` existed because hooks or window polls covered that time, and both are removed. The fixed accuracy is 8 (today's default, `TurboMode` on).
- **Cursor:** `GetCursorInfo` is the only source of truth for both sources. DXGI pointer shapes are not used. The software cursor is drawn into the DIB with save/draw/check/restore, so that the DIB holds a clean desktop between passes.
- **All pixel writes into the DIB happen in `CaptureSource::commit`.** The common pass calls `GrabRegion(rgn, false)` (Task 1 removes the `driver` parameter), which only clips and scales. `GdiSource::commit` does its own BitBlts: the full-screen scan, or `CaptureScreen` of the region. Otherwise a blit after the cursor draw would erase the cursor.
- **Move rectangles are not sent as RFB CopyRect.** `CalcCopyRects` is not used with DXGI. CopyRect can come later.
- **Return from GDI to DXGI:** retry with backoff 1, 2, 4 … 30 s, and at once on each desktop or display change.
- **Alpha byte:** DXGI writes A = 255, and GDI writes X = 0. Each source switch therefore marks the whole area as changed once. This is accepted, because source switches are rare.
- **Rejected during the reviews:**
  - Deferring full update requests until the next capture. The first send to a client already waits for `initialCapture_done`, and a later full request sends the latest back buffer.
  - Reworking `FastDetectChanges`: the GDI scan stays as it is. Its `Sleep(idle_counter)` of up to 1 s under the lock when the screen is idle also stays.
  - `ClearBack` on client join without the lock. This was fixed separately (`docs/plans/completed/20261215-clearback-without-update-lock.md`): `ClearBack` now runs only on the desktop thread's reinitialise path.

## Non-obvious facts from discovery

- **Lock order is update lock, then `m_clientsLock`.**
  - `vncServer::UpdateWanted` takes `m_clientsLock`, then each `vncClient::UpdateWanted` takes the desktop `m_update_lock`.
  - `DesktopWndProc(WM_DRAWCLIPBOARD)` takes `m_update_lock` (277), then `vncServer::UpdateClipTextEx` takes `m_clientsLock`.
  - So the demand check must run under `m_update_lock`. Only the GPU readback (`AcquireNextFrame`, `CopyResource`, `Map`) may run without the lock.
- **The DIB is shared through an alias.** `vncBuffer::CheckBuffer` makes `m_mainbuff` an alias of the DIB (`OptimisedBlitBuffer()`). `vncDesktop::CopyToBuffer` returns early when the destination is the DIB. The encoders read `m_backbuff`.
- **`EnableOptimisedBlits` can fall back to `CreateCompatibleBitmap` with `m_DIBbits = NULL`**, and `ThunkBitmapInfo` can keep 8 or 16 bpp. DXGI writes B8G8R8A8 rows straight into the DIB.
- **`initialCapture_done` is per client, `initialupdate` is per desktop thread.**
  - `vncClientUpdateThread` does not send until the client's `initialCapture_done` is set.
  - Today `run_undetached` calls `initialCapture_done()` even when the check region was empty.
  - `initialupdate` is not reset by a desktop restart.
- **`InputDesktopSelected()` returns 2 for "app lockout"** (UAC or a secure desktop while winvnc runs as an application). `handle_display_change` then writes a notice with `WriteMessageOnScreen`, outside any lock today.
- **File transfers and display changes.**
  - `run_undetached` skips `handle_display_change` while `IsThereFileTransBusy`.
  - An inner guard skips the restart, but it still clears the trackers, sets `m_old_monitor` and clears `m_displaychanged`, so the change is lost.
- **`StartInitWindowthread` waits on `restart_event`, but `InitWindow` signals it also on failure.**
- **Startup order.** `vncDesktop::Startup` calls `InitBitmap` before `EnableOptimisedBlits` creates `m_DIBbits`. `InitBitmap` gives `SetBorderWindow` a zero-origin rectangle, so the sharing border frame is wrong for a monitor that is not at the desktop origin.
- **PreConnect and the app-lockout notice are synthetic frames.** The PreConnect picker is drawn only when `IsEncoderSet()`, and that excludes Raw.
- **`CheckRect` samples `bytesPerBlockRow / accuracy` bytes for each row.** At accuracy 8, a block one pixel wide (4 bytes) compares 0 bytes, so the block never shows a change.
- **Filter hooks in the sink.**
  - Timer 100 is armed only by `WM_HOOKCHANGE(1)`, which `StartStophookdll` sends. `block_input`'s fallback checks `m_hookinited`, which the hook setup sets.
  - The plural `SetKeyboardFilterHooks`/`SetMouseFilterHooks` come from `schook64.dll`.
- **Single non-primary monitor works today only in driver mode.**
  - `vncDesktop::SetSW` cycles through each monitor only in its `m_screenCapture` branch. The GDI branch toggles between primary and all.
  - `SetMonitor` accepts `nbr <= nr_monitors`. `MULTI_MON_PRIMARY` is 0 and `MULTI_MON_ALL` is 99.
  - `SetBitmapRectOffsetAndClipRect` sets `m_ScreenOffset` to the primary monitor for any single monitor.
  - `Checkmonitors` (`vncMultiMonitor.cpp`) renumbers the secondary monitors, so after an unplug an index can point to another monitor.
  - `vncServer::Authenticated` applies the viewer's all-monitors preference (`SetAllMonitors`).
- **`run_undetached` changes `m_old_monitor` on purpose after the initial update.** In the driver model this forced a view change. In the GDI model it would start a bitmap re-init at once.
- **`handle_display_change` checks the viewer's resize support even for a switch between two monitors of the same size.** When it rejects a switch, it still consumes the request, but it leaves the DIB on the old area.
- **`vncclient.cpp` has `settings->getDriver()` branches in the pointer-event mapping (`vncClientThread::run`).**
  - `m_single_display` is set from the desktop.
  - When the origin changes, the saved pointer position is not cleared.
  - `CheckVideoDriver` is called from `SettingsManager` (defaults, load) and `PropertiesDialog` (`onCommand`, `onTabsAPPLY`).
- **ExtDesktopSize state.** When the viewer offers ExtDesktopSize, `NotifyUpdate` sets `m_NewSWUpdateWaiting` on the first full request. `SendUpdate` can then send NewFBSize with `NewsizeW`/`NewsizeH` still 0, unless the Ext branch sent first.
- **`vncDesktop::CaptureMouse` has three problems.**
  - It reads the position again.
  - It rejects a cursor at x = 0 or y = 0.
  - `MouseRect` uses `SM_CXCURSOR`/`SM_CYCURSOR`, but `DrawIconEx` draws at the real size of the cursor. A save/restore based on `MouseRect` would leave trails.
  - `vncencoderCursor.cpp` `SendCursorShape` shows how to find the real size.
  - `vncclient.cpp` `rfbSetScale` divides `m_cursorpos` in place.
  - The client update thread also reads `m_cursorpos` (`GetMousePos`). It stays maintained for that reader, and the footprint is a separate member.
- **Scaling rounds the exclusive end down in two places.** `vncBuffer::ScaleRect` and `vncBuffer::CheckRect` both do it, and `GreyScaleRect` follows `ScaleRect`. With scale 2, `[0,1)` becomes empty. GDI's large poll blocks hid this.
- **Hook remains in kept code:**
  - `VNCHooks.h` is included by `vncdesktop.cpp`, `vncDesktopSW.cpp` and `vncMultiMonitor.cpp`.
  - `g_hookstring` is read by `vncmenu.cpp` `setToolTip` and `~vncDesktop`.
  - `stop_hookwatch`, and `CIPC g_obIPC` in `vncdesktopthread.h`. The `CIPC` constructor creates a file mapping, and `IPC.cpp` is in `SERVER_SRC`.
  - `block_input` posts `WM_HOOKCHANGE 2` for the filter-hook fallback.
  - After the hooks are removed, `trigger_events[1..3]` and `rgnpump` have no producer. Event 3 is also set by `WM_MOUSESHAPE`, which the hooks send.
- **`autocapt` / `G_USE_PIXEL`** (`benchmark.cpp`, `PixelCaptureEngine`, `UpdateCaptureROP`) choose between BitBlt and GetPixel capture.
- **`can_be_hooked` means "on the default desktop".** The sink window uses it to gate the clipboard viewer and its timers.
- **Blank screen.**
  - The layered blank window uses `SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE)` to stay out of the capture, and this also covers DXGI.
  - On Windows 10 before build 19041, `SetBlankMonitor` turns the monitor off with `SC_MONITORPOWER`. `run_undetached` sends it again when `m_screen_in_powersave && (!CaptureAlphaBlending() || VideoBuffer())`. `VideoBuffer()` was true with ddengine.
- **`winvnc.cpp` `WinMain` matches command-line switches by prefix (`strncmp`).** If the `-installdriver` check is removed, that switch matches `-install` and installs the service.
- **Other virtual display code:**
  - `winvnc.cpp` `WinMain`,
  - the `vncServer` constructor and destructor,
  - `vncclient.cpp`: attach and disconnect, `m_virtualDisplaySupported` in the ExtDesktopSize reply, the ExtViewSize send, and the `displayname` lookup in `NotifyUpdate`.
- **Installer.**
  - `installer/UltraVNC_raden_x64.iss` ships `ddengine64.dll` from `installer/raden/`. The root `ddengine64.dll` is git-ignored, a local copy, and is not touched.
  - `[InstallDelete]` for it is conditional today.
- **DXGI.**
  - `IDXGIOutput1::DuplicateOutput` always gives B8G8R8A8 frames.
  - The first frames after `DuplicateOutput` can be black or partial (Chromium waits for a frame with a non-zero `LastPresentTime` before it trusts the image).
  - The manifest declares `permonitorv2`, so DXGI `DesktopCoordinates` are the same as the GDI virtual coordinates.
  - The Makefile already links `-ld3d11 -ldxgi`, and mingw-w64 has `dxgi1_2.h`.
- **Build gates.**
  - The Makefile builds with `WARN := -w`, so warnings show only with `make server WARN=-Wall`.
  - The `tests/*.py` harnesses need MSBuild. The host has Apple clang, and there is no wine.

## Testing

- **Each task:** `make server` must build `build/mingw64/winvnc.exe`. For the warning check, remove the objects of the files that the task adds or changes, then run `make server WARN=-Wall`. The object rules do not track `WARN`.
- ➕ New files must produce zero `-Wall` warnings, including the host-compiled geometry test. Existing files changed by a task must produce no new warnings compared with the task's parent under the same compiler flags.
- **Tasks 5–7:** `make test` (added in Task 5) must also pass. It builds and runs `tests/capture_geometry_test.cpp` with the host compiler (`$(HOSTCXX)`, default `c++`). The test covers `CaptureGeometry.h`:
  - the outward rounding of scale cells (`[0,1)` at scale 2, odd buffer sizes),
  - the `CheckRect` sample (offset and length) for every phase at accuracies 1, 4 and 8, with blocks 1 pixel wide and wider, where offset + length stays within the row,
  - the four rotations,
  - negative output origins,
  - clipping to the selected area,
  - a row pitch larger than the width.
- **Manual checks on Windows:** the implementer cannot run `winvnc.exe` on macOS. Each task lists the manual checks that it affects. Post-Completion repeats the full set.

## Tandem

| Task | Writer | Reviewer |
|------|--------|----------|
| 1 | codex | claude |
| 2 | codex | claude |
| 3 | claude | codex |
| 4 | claude | codex |
| 5 | claude | codex |
| 6 | claude | codex |
| 7 | claude | codex |

## Implementation Steps

### Task 1: Remove the driver path, the external engine and the virtual display

Components: server capture plumbing, server settings/UI, client protocol handling, build, installer.

After this task, GDI polling (with hooks, as now) is the only capture path, and its geometry is the current GDI branch. Remove each `m_screenCapture`/`m_hookdriver`/`VideoBuffer()` branch, and keep the non-driver side as the only code. `SetHookings` in `vncServer` keeps only its hook part until Task 2.

- [x] remove the engines and their build pieces:
  - `DeskdupEngine.*`, `videodriver.*`, `videodrivercheck.cpp` (`CheckVideoDriver` and its callers), `ScreenCapture.*`
  - `res/ddengine.dll` and the `IDR_DLL1` resource
  - `LoadDllFromMemory::loadDDengine`. Drop `winvnc/loadmemory/` from `SERVER_SRC` if nothing in the non-`SC_20` build uses it any more.
- [x] remove the driver mode:
  - `InitVideoDriver`, `ShutdownVideoDriver`, `handle_driver_changes`, `copy_bitmaps_to_buffer` and `ThreadCheckMirrorDriverUpdates`
  - `trigger_events[6..7]` and their placeholder events. `WaitForMultipleObjects` waits on the remaining count.
  - `WM_APP+10/11/12`
  - the `m_videodriverused` state and the `driver` parameter of `vncBuffer::GrabRegion`/`GrabRect`, and the `ClearBack` branch
  - the driver-model branches in `vncDesktopSW.cpp` and `handle_display_change`
  - the `Driver` and `ddEngine` settings and their controls (`IDC_DRIVER`, `IDC_CHECKDRIVER`, `IDC_STATICELEVATED`), and the driver state in `vncServer`
  - the `getDriver()` branches in `vncClientThread::run`
- [x] remove the virtual display:
  - `VirtualDisplay.*` and its callers. `WinMain` keeps a no-op branch for `-installdriver`, so that the switch does not match `-install`.
  - the `EnableVirtual` setting, single-extend mode and ExtViewSize
  - the ExtDesktopSize negotiation (the encoding is ignored, and the first-request flags and the Ext branch of `SendUpdate` are removed)
  - the `displayname` lookup in `NotifyUpdate`
  - `rfbSetDesktopSize` is still read from the socket and ignored, and real resizes still send NewFBSize
- [x] the blank-screen `SC_MONITORPOWER` resend condition loses `VideoBuffer()`. Task 6 adds "the source is DXGI" in its place.
- [x] build, installer and docs:
  - update the Makefile source list
  - delete `winvnc/winvnc/winvnc.vcxproj*`, `winvnc/winvnc.pro`, `winvnc/winvnc.sln` and `cmake/winvnc/`
  - `installer/UltraVNC_raden_x64.iss`: stop shipping `ddengine64.dll`, make its `[InstallDelete]` unconditional, update the header comment
  - delete `docs/backlog/blank-paint-mirror-pseudo-monitors.md`, which no longer applies. The user moved `docs/ddengine-spec.md` out of the worktree before the run.
- [x] `make server` builds. The `WARN=-Wall` rebuild produced 89 warnings in touched files, down from 102 at the parent commit, with zero new diagnostics. Windows manual checks remain pending:
  - GDI capture on one and two monitors
  - a viewer that offers NewFBSize and ExtDesktopSize (TigerVNC) connects and gets a correct first frame, then sends `SetDesktopSize` and a normal request
  - the Properties dialog opens and saves

### Task 2: Remove the hooks, keep local input blocking

Components: server capture plumbing, server input blocking, server settings/UI, build, installer.

After this task, GDI capture is the full-screen `FastDetectChanges` scan on every pass, at accuracy 8, plus the periodic full check. Local input blocking uses `BlockInput`, with the low-level filter hooks in winvnc as the fallback.

`EnableWin8Helper` no longer affects the filter hooks. Today `DesktopWndProc` also arms them for the helper, in both the vnchooks and the schook branches (`InitWindow` loads `schook_legacy64.dll` too). The one requested state does not include the helper.

- [x] move the low-level keyboard and mouse filters (`WH_KEYBOARD_LL`/`WH_MOUSE_LL`) into winvnc, owned by the sink window thread:
  - one requested state, applied at sink start, after a restart and on each change
  - the client input thread asks the sink to apply the fallback when native blocking is unavailable
  - ➕ A viewer requesting a block owns the native `BlockInput` call on its input thread. The sink applies the configured `DisableLocalInputs` setting and also covers desktop restarts until the client reasserts the native block.
- [x] remove the rest of the hooks:
  - `winvnc/vnchooks/` and `cmake/vnchooks/` with its `add_subdirectory`
  - the `vnchooks.dll` Makefile target and its entry in `BINARIES`
  - the installer line, and an unconditional `[InstallDelete]` for `{app}\vnchooks.dll`
  - the schook loading (`schook64.dll`, `schook_legacy64.dll`) and its plural filter functions
  - the `VNCHooks.h` includes
- [x] remove the hook code from winvnc:
  - `m_hookdll`, `On_Off_hookdll`, `StartStophookdll`, `Hookdll_Changed`, `SetHooks`/`UnSetHooks`, `vistahook.cpp`
  - the schook ring buffer, `hookwatch`, `stop_hookwatch`, `g_hookstring` and its readers, `g_obIPC`, and `IPC.cpp`
  - `PollWindow`, the foreground and under-cursor polling, and the 50 ms gate in `do_polling`
  - `trigger_events[1..3]`, `rgnpump` and `lock_region_add`, which have no producers any more
  - ➕ The remaining update, full-update and quit events use named, contiguous indices so the wait set contains three valid handles.
- [x] remove the `Hook`, `TurboMode`, `Poll*` and `autocapt` settings with their controls and resources. Retire `G_USE_PIXEL` and the GetPixel capture choice. The MaxFPS slider is always enabled.
- [x] rename `can_be_hooked` to `m_onDefaultDesktop`, with the same meaning
- [x] `make server` builds. The `WARN=-Wall` rebuild introduced zero warnings in touched files. The seven localized resource scripts compiled with MinGW windres. Windows manual checks remain pending:
  - disable local input from the viewer, both as a service and as a non-elevated application. Input returns after unblock and after the viewer disconnects. With only `EnableWin8Helper` on, local input stays enabled.
  - clipboard in both directions, before and after a desktop switch
  - GDI: drag a window and draw with the mouse

### Task 3: One geometry model with selectable single monitors

Components: server desktop geometry, server display-change handling, client pointer mapping.

The GDI geometry model must handle any single monitor, because the removed driver model was the only one that did. This task only changes geometry. The capture is still GDI.

- [x] one requested selection: a monitor device name, or all monitors
  - `SetSW` and `SetMonitor` set it. `SetSW` cycles through each monitor and then all monitors. `SetMonitor` checks `[0, nr_monitors)` or `MULTI_MON_ALL`.
  - after `Checkmonitors`, the name is resolved to the current index. A name that no longer exists changes to the primary monitor.
  - the viewer's all-monitors preference from `vncServer::Authenticated` sets the initial selection
  - ➕ The selection is a `MonitorSelection` (all, or a device name). Viewer threads write the request under `m_selectionLock`; the desktop thread keeps the selection of the captured area and compares the two each pass. When `InitBitmap` falls back from a gone monitor to the primary, a request that still names the gone monitor follows, so a returning monitor does not take the view back. The `vncBuffer` all-monitors flag is removed.
- [x] offsets from the selected area:
  - `SetBitmapRectOffsetAndClipRect`, `InitBitmap` and `GetSize` use the selected monitor
  - `m_ScreenOffset` = the area origin, and `m_SWOffset` = 0
  - `CaptureScreen` and the cursor code read only `m_ScreenOffset`
  - a monitor switch creates the bitmap again, also when the size does not change
  - ➕ `SetBitmapRectOffsetAndClipRect` became `SetCaptureArea(x, y, width, height)`. `FastDetectChanges` no longer subtracts the screen offset from buffer coordinates for the desktop-icon block.
- [x] `Startup` fails unless the DIB is a 32-bpp DIB section with a non-null `m_DIBbits`. Check this after `EnableOptimisedBlits`, because `InitBitmap` runs before the DIB exists. `PreConnectInitBitmap` keeps its synthetic 640×640 area without a monitor lookup.
- [x] `SetBorderWindow` gets the selected area in desktop coordinates
  - ➕ The border window positions itself with that rectangle and paints its frame from its client rectangle; it painted with the same rectangle before, which is offset for a monitor away from the origin.
- [x] `handle_display_change`:
  - check resize support only for a real size change
  - a rejected switch restores `m_current_monitor` and the all-monitors state to the current area
  - ➕ `m_current_monitor` is removed: `InitBitmap` resolves the index from the selection, so a rejected switch resets the request to the current selection instead. `handle_display_change` enumerates the monitors once under lock 273, and both the switch check and `InitBitmap` use that snapshot (`run_undetached` enumerates before the first `Startup`). `m_displaychanged` is atomic and taken with an exchange before the enumeration, so a notification during the restart survives to the next pass; a restart deferred by a file transfer puts it back. Single-display pointer mapping follows `SM_CMONITORS`, not the count of readable monitors. `Checkmonitors` skips a monitor whose settings cannot be read, keeps the list contiguous with the primary first, and uses the virtual screen when no monitor can be read.
  - ➕ Every restart queues an exact check (`m_exact_check_pending`), because at the same size the back buffer keeps the previous area's pixels and the sampled check can miss differences.
  - remove the forced `m_old_monitor` change after the initial update in `run_undetached`
- [x] `vncClientThread::run`: map pointer events with `m_ScreenOffset` only. `m_single_display` follows the physical monitor count, and the saved pointer position is cleared when the origin changes.
  - ➕ The pointer path takes the origin, the single-display flag and the origin-changed flag as one snapshot under `m_pointerOriginLock`, which `SetScreenOffset` also holds.
- [x] `make server` builds. The `WARN=-Wall` rebuild introduced zero warnings in touched files. Windows manual checks remain pending:
  - three monitors: the cycle primary → second → third → all, pointer clicks and cursor position on each
  - unplug the selected middle monitor
  - a viewer that asks for all monitors at connect
  - the session picker (PreConnect)
  - the sharing border frame on a monitor left of the primary

### Task 4: CaptureSource interface and the desktop loop cadence

Components: server capture plumbing, desktop thread, sink window start.

`CaptureSource` is the interface that Tasks 5–7 build on. Its contract:

- `start(area)` returns started, or a failure with its HRESULT. It never waits. `vncDesktop::Startup` calls it, and `handle_display_change` runs that under lock 273.
- `ready()` says whether the source has a complete image. GDI is ready at once. DXGI becomes ready when all outputs are seeded (Task 6).
- `prepare()` runs without the lock and does the expensive acquire work. It returns one of: nothing new, frames to commit, or a failure with its HRESULT.
- `commit(region)` runs under `m_update_lock`. It writes all pixels into the DIB and adds the region that may have changed.
- `finish()` runs after the lock. It releases everything that `prepare` acquired, also when the pass stopped part of the way.
- `stop()`.

`GdiSource` wraps today's GDI capture:

- `prepare` and `finish` do nothing.
- `commit` runs the full-screen `FastDetectChanges` scan, or `CaptureScreen` for the region rectangles. Make `FastDetectChanges` reachable for it (it is protected now).

`vncDesktop` owns the source. It creates and stops the source together with the bitmap. `PreConnect` has no source and keeps its synthetic image.

- [x] add `CaptureSource.h` and `GdiSource.{h,cpp}` (and add them to `SERVER_SRC`). The pass calls `GrabRegion(rgn, false)`.
  - ➕ `GdiSource::commit` also holds the periodic full check (every 21 passes) and the WinPE alpha removal from `do_polling`. `do_polling` and the thread's `capture` flag are removed. When the full-screen blit fails, commit blits the region rectangles. `GdiSource` is a friend of `vncDesktop` for `FastDetectChanges` and `BlitScreen`.
- [x] loop cadence in `run_undetached`:
  - wait on `UpdateEvent`, `FullUpdateEvent` and `QuitEvent` until the next deadline = previous pass + max(`MIN_UPDATE_INTERVAL`, 1000 / `MaxFPS`)
  - the deadline moves on every pass, also an idle one
  - `UpdateEvent` is merged into the deadline, and quit ends the loop at once
  - ➕ After each wake, quit is checked first, `UpdateEvent` and `FullUpdateEvent` are reset (`FullUpdateEvent` adds the full area and sets `m_exact_check_pending`), and the pass runs once the deadline has passed, whatever woke the wait. The CPU sampling uses its own pass counter. `MaxFPS` is atomic and clamped in `setMaxFPS`, before it is published.
  - remove the extra `Sleep` and the dispatch after a failed `restart_event` wait
  - `StartInitWindowthread` checks that the wait succeeded and that the window exists
- [x] pass order:
  - `handle_display_change` runs on every pass, without regard to demand. While a file transfer is busy, it defers the change before it changes any state, and the app-lockout handling stays active. Its `WriteMessageOnScreen` runs under `m_update_lock`.
  - ➕ The file-transfer check returns early before `m_displaychanged` is taken, and again under lock 273 before any state changes, where it puts the taken display change back. The app-lockout notice is drawn in the pass under lock 275, after any restart, so it lands on the current DIB. The input desktop is sampled on every pass after `handle_display_change` (`update_app_lockout`), so a UAC prompt during its restart sleep still skips the capture, and leaving the lockout restarts capture on the next pass.
  - the demand is read under `m_update_lock`
  - `prepare` runs without the lock
  - `commit`, the cursor steps, `GrabRegion`, `CheckRegion` and the client updates run under lock 275
  - `finish` runs after the lock
  - `initialCapture_done()` is set only after a non-empty check of a valid frame. A valid frame is a ready source, the drawn PreConnect picker, or the app-lockout notice. These synthetic frames run the check/send path without acquisition. The picker is drawn without the `IsEncoderSet()` gate, so Raw viewers get it too.
  - `initialupdate` is reset by a desktop restart.
  - ➕ A pass whose frame is not valid skips the check and keeps `rgncache`, so the area is checked with the first valid frame. `CalcCopyRects` runs only on a captured frame (a ready source), after commit, so synthetic and incomplete frames never move back-buffer pixels. `GdiSource` is ready after a successful full-area blit, and not for a pass in which a blit failed.
  - ➕ `StartInitWindowthread` returns false when the sink cannot start on the Default desktop, and `Startup` fails then. The source starts last in `Startup`.
  - a pass with nothing new still processes `FullUpdateEvent` and the cursor damage
  - ➕ keep what `docs/plans/completed/20261215-clearback-without-update-lock.md` added to this loop. `FullUpdateEvent` sets `m_exact_check_pending`. The pass runs on `updatewanted || m_exact_check_pending`. That pass's `CheckRegion` runs at `SetAccuracy(1)` and restores the previous divisor. The flag is cleared only after a pass without a CopyRect region. The Ultra2 2 s full-frame timer runs only when `updatewanted`. `vncServer::initialCapture_done` wakes a client whose first update was taken before the capture.
- [x] `InputDesktopSelected() == 2` skips the capture. `MaxFPS` is clamped to at least 1 when it is loaded.
- [x] `make server` builds. The `WARN=-Wall` rebuild introduced zero warnings in touched files, and none in the new files. Windows manual checks remain pending:
  - the session picker with a Raw-only viewer
  - idle CPU and typing latency
  - the UAC notice as an application
  - quit during a long wait
  - a resolution change during a file transfer

### Task 5: Clean software cursor and exact scaling

Components: server cursor rendering, server buffer scaling, build (test target).

This is needed before DXGI, because DXGI never reports the cursor area as dirty.

- [x] add `CaptureGeometry.h`, with no Windows dependencies, which holds:
  - the outward rounding of scale cells, used in `ScaleRect`, `CheckRect` and `GreyScaleRect`, bounded by the complete cells at odd buffer sizes
  - the `CheckRect` sample for row phase `nRowIndex`, as an offset and a length:
    - the length is never less than one pixel
    - a block narrower than `accuracy` pixels compares its full row from offset 0
    - offset + length never passes the end of the row
    - both comparison paths in `CheckRect` (with and without the cache) use it
- [x] add `tests/capture_geometry_test.cpp` and a `make test` target that uses the host compiler (`HOSTCXX ?= c++`)
  - ➕ `make test` builds `$(BUILD)/host/capture_geometry_test` with `-std=c++17 -Wall -Wextra` and runs it. `vncBuffer::ScaledCells` adapts `rfb::Rect` to `ScaleOutward`.
- [x] cursor footprint:
  - the cursor code takes one `GetCursorInfo` snapshot (position, handle, visibility) and finds the drawn size as `SendCursorShape` does
  - it keeps the clipped footprint in its own unscaled member, and `m_cursorpos` stays maintained for the client update thread
  - a cursor at x = 0 or y = 0 is accepted
- [x] pass order:
  - add the previous and the new footprint to the region before `commit`
  - after `commit`, save the clean pixels, draw, run `GrabRegion` and `CheckRegion`, and restore the pixels
  - when the cursor is hidden, leaves the area, or the viewer changes between software and rich cursor, the previous footprint is added once and cleared
  - the rich-cursor shape-change path no longer draws into the DIB
  - ➕ `vncDesktop::TakeCursorSnapshot` replaces `CaptureMouse`; `DrawSoftwareCursor`/`RestoreSoftwareCursor` save and restore the clean pixels; `vncBuffer::GrabMouse` is removed. The footprints are added on every pass, not only when the cursor moved, so a shape change in place is sent too. The cursor is drawn only on a captured frame (a ready source), never on the picker or the lockout notice.
  - ➕ The previous and the new footprint are checked at accuracy 1, apart from the rest of the region: erasing or drawing a cursor can change only thin lines that the sampled check misses.
  - ➕ A CopyRect whose source or destination comes within a scale cell of either footprint is dropped and its destination checked instead, because a copy reads the back buffer, which still holds the previous cursor. A pass without a valid frame keeps the previous footprint pending.
  - ➕ `CheckSample` splits each row into `accuracy` consecutive parts that cover every pixel (the remainder included), and an empty rect scales to an empty rect. `GreyScaleRect` handles scale 1 only; `ScaleRect` blends and reduces scaled cells.
- [x] `make server` and `make test` pass. The `WARN=-Wall` rebuild introduced zero warnings in touched files, and none in `CaptureGeometry.h` or the test. Windows manual checks remain pending (GDI):
  - the software cursor moved and hidden over a static area (no trail)
  - the rich cursor
  - server-side scale 2 with one-pixel changes

### Task 6: DxgiSource

Components: server capture (new source), blank screen.

`DxgiSource` start:

- For each output that intersects the area, create a D3D11 device on its adapter and call `IDXGIOutput1::DuplicateOutput`.
- Each output gets a persistent staging texture.
- `start` fails unless the DIB is 32 bpp (guaranteed by Task 3).

Seed:

- At start, the area gets one GDI BitBlt, so that the first frame is complete.
- An output counts as seeded when it gives its first frame with a non-zero `LastPresentTime`. That frame is copied completely.
- When all outputs are seeded, the full area is checked once. Until then the source is not ready, so `initialCapture_done` is not set.
- Seeding is bounded to 2 s after `start`. Each pass checks the deadline, also a pass with nothing new. If an output is still not seeded after the deadline, the desktop changes to `GdiSource` with a full check. The wait is never inside `start` or `Startup`.
- The seeded state of each output is kept across passes of one duplication. A new duplication (after a loss) starts with all outputs unseeded, because changes during the loss can be missing from later dirty rectangles.

Each pass:

- `prepare`, for each output: `AcquireNextFrame(0)`.
  - A frame with `AccumulatedFrames == 0` (pointer only) is released without readback.
  - Otherwise: get the move and dirty rectangles, `CopyResource`, `Map`.
- `commit`: copy the dirty rectangles and the move destinations from the mapped image into the DIB, with rotation, the area origin subtracted, and `RowPitch` respected. Report them with `SetAccuracy(1)`.
- `finish`: `Unmap`, `ReleaseFrame` for each output that acquired.

The rotation, the mapping from output to DIB, the clipping and the row copy are added to `CaptureGeometry.h`.

- [x] add `DxgiSource.{h,cpp}` (and add it to `SERVER_SRC`). `vncDesktop` tries `DxgiSource` first and uses `GdiSource` when `start` fails, and logs the HRESULT.
  - ➕ Each output gets its own D3D11 device. The seed deadline is armed by the first `prepare`, because `run_undetached` can wait up to 5 s for the viewers after `Startup`; it fails only an output that is still unseeded and gave no seed frame in that pass. The seed timeout makes `prepare` return `Failed` with `DXGI_ERROR_WAIT_TIMEOUT`; until Task 7, every `Failed` prepare ends the pass's frame (`finish`), changes to `GdiSource` (`vncDesktop::FallBackToGdi`) and queues the full area with `m_exact_check_pending`.
  - ➕ The rotation follows `DXGI_MODE_ROTATION` as a clockwise turn of the texture to the desktop, as WebRTC's DXGI capturer does; the dirty and move rectangles are in texture coordinates. The texture size comes from the acquired frame, not from `DXGI_OUTDUPL_DESC.ModeDesc` (which WebRTC treats as desktop orientation), and the staging texture follows it; a frame that, rotated, does not cover the output gives `DXGI_ERROR_ACCESS_LOST`. The first frame of each output logs the frame size, the mode size and the rotation for the manual rotated-monitor check.
  - ➕ Some systems draw the pointer into the duplicated image; DXGI then reports it as not visible. DXGI's pointer state follows the Desktop Duplication sample: a hidden report counts only from the output that reported last, and a report from another output only if its `LastMouseUpdateTime` is newer than the last accepted report. The pointer counts as separate when `GetCursorInfo` hides it, shows it outside every duplicated output, or shows it on the output whose last accepted report is visible. Until then the source works hybrid: `prepare` acquires the frames and their rectangles but does not read the image back, and `commit` takes the changed areas (and a seed frame's whole output) with GDI BitBlt, which never contains the pointer. There is no time limit: a wrong guess costs speed, not correctness, and is better than a lasting switch to GDI (user decision after the Fable review).
  - ➕ `start` returns every enumeration error (Session 0 gives `DXGI_ERROR_NOT_CURRENTLY_AVAILABLE`) and fails when the GDI seed blit fails. A seeding DXGI source runs its pass also without viewer demand, so the seed deadline holds on idle passes. A frame with image changes but no metadata copies the whole output, as WebRTC does; metadata with no rectangles is nothing new.
- ⚠️ Task 6 stopped after the third review round. Codex (blocking): in the unconfirmed-pointer path `commit` ignored a failed `BitBlt`/`GdiFlush`, still added the rectangle and could mark an output seeded, after DXGI had consumed the damage. Claude agreed. User decision: resume with the fix and Fable's findings, one more Codex review. Fix: `GdiFlush` before the blits, then a failed `BitBlt` or a FALSE `GdiFlush` sets `m_failed`; that pass marks no output seeded, `ready()` is false so the check is skipped and the region kept, and the next `prepare` returns `Failed`, so GDI takes over with a full exact check.
- [x] DXGI skips `CalcCopyRects`
  - ➕ `CaptureSource::usesCopyRects()`, true for GDI and false for DXGI.
- [x] the blank-screen `SC_MONITORPOWER` resend uses "the source is DXGI" where it used `VideoBuffer()`
- [x] extend `tests/capture_geometry_test.cpp`: the four rotations, negative output origins, clipping to the area, and a pitch larger than the width
- [x] `make server` and `make test` pass. The `WARN=-Wall` rebuild introduced zero warnings in touched files, and none in `DxgiSource.cpp`. Windows manual checks remain pending:
  - one monitor, two monitors (all, and each alone), a rotated monitor
  - typing and scrolling, idle CPU
  - a second output that is slow to give its first frame at startup, and one that never gives a frame (GDI after 2 s)
  - the blank screen (layered window, and `SC_MONITORPOWER` on an older Windows 10 build)

### Task 7: DXGI recovery and the return from GDI

Components: server capture, desktop switching.

These are handled on the desktop thread and do not use the full desktop restart, which sleeps under the lock and waits for file transfers. A desktop switch already stops the source through `vncDesktop::Shutdown`, so no extra release step is needed.

- [x] `DXGI_ERROR_ACCESS_LOST`:
  - release all duplications
  - on the next pass, after `handle_display_change`, duplicate again and seed all outputs again (bounded as in Task 6)
  - after 3 failures, change to `GdiSource`
  - ➕ `vncDesktop::CaptureFailed` releases the source; a lost duplication or device (`ACCESS_LOST`, `DEVICE_REMOVED`, `DEVICE_RESET`) leaves no source until `MaintainSource` duplicates again on the next pass, after `handle_display_change`, with new devices. The loss and every failed re-duplication count; the third changes to GDI. Any other DXGI failure (seed timeout, failed blit) changes to GDI at once. The count and the retry delay reset once DXGI is ready. A pass without a source checks nothing and keeps `rgncache`; the seeding gate runs such passes also without viewer demand.
- [x] `DXGI_ERROR_DEVICE_REMOVED`/`DEVICE_RESET`: create the device again, then the same path
- [x] while on GDI:
  - try DXGI again after 1, 2, 4 … 30 s, and at once on a desktop or display change
  - ➕ After the revmux review, the retry starts the DXGI source as a candidate beside GDI (`vncDesktop::m_candidate`). `MaintainSource` runs its `prepare` every pass in candidate mode: it acquires, tracks seed frames and the pointer, releases at once and never writes the DIB, while GDI stays live and captures every change those acquires consume. A ready candidate is promoted with a full exact check, and its first live commit fills the whole area with GDI, because its last acquire can consume a change no GDI poll captured; a failed or timed-out one is dropped, GDI stays, and the retries go on. Before, a candidate that never seeded stopped all updates for 2 s on every retry.
  - a success changes back to DXGI and seeds
  - each source change is logged with its HRESULT
  - ➕ `Startup` resets the recovery state and tries DXGI first, which is the immediate retry on a desktop or display change. `MaintainSource` runs on every pass before the demand check (not in PreConnect or the app lockout), so the retries and the recovery also run while nobody wants updates. Every source change queues the full area with `m_exact_check_pending` and logs the HRESULT, also a successful start. `GdiSource::start` clears the saved foreground window rectangle, so `CalcCopyRects` does not copy from where a window was before DXGI captured.
  - ➕ `DxgiSource::start` no longer writes the DIB: the GDI fill of the area moved to the first `commit`, under the update lock, because the retry from GDI calls `start` outside it. A failed fill sets `m_failed` like a failed hybrid blit.
- [x] `make server` and `make test` pass. The `WARN=-Wall` rebuild introduced zero warnings in touched files, and none in `DxgiSource.cpp`. Windows manual checks remain pending:
  - UAC prompt and lock screen as a service
  - a static change during an access loss (for example, a window that opens behind the UAC prompt) shows after the return
  - an RDP session (GDI, then back to DXGI after the console takes the session back)
  - a resolution change, a full-screen application, a monitor unplug
- [x] move this plan to `docs/plans/completed/`

## Post-Completion

These checks are manual, on Windows 10 or 11 with the installed Raden build:

- one, two and three monitors: all, each alone, cycled from the viewer, one monitor rotated 90°, unplug of the selected monitor
- winvnc as a service: UAC prompt, lock screen, user switch, logoff/logon
- winvnc as a non-elevated application: the UAC notice, local input disable
- an RDP session to the machine (GDI fallback), then the return to DXGI
- a resolution change while a viewer is connected, also during a file transfer
- software cursor and rich cursor over static and moving content, server-side scale 2
- blank screen with DXGI and with GDI
- clipboard in both directions across desktop switches
- TigerVNC (ExtDesktopSize) and the UltraVNC viewer
- idle CPU and typing latency compared with the old ddengine build
- two viewers at the same time, and a viewer that joins while the other one works
- upgrade over an installation that has `ddengine64.dll` and `vnchooks.dll`: both are removed
