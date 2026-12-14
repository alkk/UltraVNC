# Screen blanking: configurable logo and text

## Overview

When the viewer blanks the server monitor, winvnc shows today a `background.bmp` from the exe folder stretched over the whole virtual screen, or the built-in `IDB_LOGO64`. Kiosk deployments need a branded maintenance screen instead: a logo with a line of text below it, centred on each monitor (sample: white background, logo, "Kiosk is under maintenance" in bold navy).

The new layout is configured in `ultravnc.ini`. Without the new keys, the legacy image selection and the stretched rendering stay. Only the geometry and message bugs of Task 2 are fixed.

Use case is a controlled kiosk environment. No security hardening is in scope. This was decided after a Codex review raised these points: a SYSTEM process parses an admin-chosen image path, the installer trust check does not cover the logo file, and the decoded size is not limited. All three are accepted as they are.

## Decisions

- **Config is ini-only.** The keys go in `[admin]` and are read at startup with the other settings. There is no Properties dialog UI and no write-back.
- **Logo formats: PNG, JPG and BMP, through WIC.** WIC is built into Windows, and PNG alpha blends on any background. GDI+ was ruled out because it is a heavier API and needs a startup/shutdown lifecycle.
- **Rendering: paint directly in `WM_PAINT`** on the existing layered window (alpha 255). These were ruled out:
  - A pre-composed bitmap of the virtual-screen size: about 66 MB for 2×4K, and it must be rebuilt when the display changes.
  - `UpdateLayeredWindow`: it fails while the window uses `SetLayeredWindowAttributes`.
- **Every monitor gets its own centred copy** of the logo and text. The single window still covers the whole virtual screen.
- **The text is ANSI/Latin only.** winvnc is an ANSI build and reads the ini with the A functions. The logo image can contain any script.
- **The logo is never made larger.** `GdiAlphaBlend` scales with point sampling, so even a smaller logo looks rough. The admin sizes the logo for the smallest monitor. A WIC scaler was ruled out.
- **A logo that fails to load shows the text only.** There is no fallback to the built-in logo, because a wrong logo on a customer kiosk is worse than no logo.
- **Link WIC with `#pragma comment(lib, "windowscodecs.lib")`** in `LayeredWindows.cpp`. This covers the 16 `winvnc.vcxproj` configurations and `cmake/winvnc/CMakeLists.txt`, and the codebase already uses this pattern. mingw ignores it and already links `-lole32 -luuid -lgdi32`.
- **Out of scope:**
  - The Win8 and Win10 before build 19041 path, which turns the monitor off with `SC_MONITORPOWER` and shows no window.
  - Non-Latin text.
  - Finding out why an existing `background.bmp` does not show.

## Configuration

These keys are in the `[admin]` section of `ultravnc.ini`:

| Key | Format | Default |
|---|---|---|
| `BlankLogo` | file path | empty |
| `BlankText` | text; a literal `\n` is a line break | empty |
| `BlankBackground` | `RRGGBB` hex | `FFFFFF` |
| `BlankTextColor` | `RRGGBB` hex | `1F2A5C` |
| `BlankFont` | font face name | `Segoe UI` |
| `BlankFontSize` | pixels; `0` or negative = 6% of each monitor's height | `0` |

- The new layout is on when `BlankLogo` or `BlankText` is not empty.
- A relative `BlankLogo` path is resolved one time, at load, against the folder of `GetFullPathName(configFile)`. In the kiosk, this folder is `ProgramData\UltraVNC`. An absolute path is used as it is. Accepted edge case: with a bare `-config foo.ini`, the ini is read from `%WINDIR%`, but the logo base is the current directory.
- A hex value that is not valid uses the default. `COLORREF` is `00BBGGRR`, so parse the 3 byte pairs into `RGB(r,g,b)`. Do not cast the value.

## Non-obvious facts from discovery

- The ini path in the session child process is the global `configFile` (`winvnc.cpp`), which `SettingsManager::Initialize` receives. `SettingsManager::iniFile` is private, and `UltraVNCService::inifile` is the wrong source in the child process. So resolve `BlankLogo` inside `SettingsManager` and expose only the resolved path.
- `LayeredWindows.cpp` reaches the settings only through the global `settings`. It does not include `SettingsManager.h` today. `load()` can rewrite the getter buffers from other threads, so copy the values once when the black-window thread starts.
- `create_black_window` creates the window with `WS_BORDER`. Then it sizes the outer window to the virtual screen, so the client area is smaller and shifted by the border. Its `AdjustWindowRect` result is never used. The virtual origin is stored as `UINT`. This does no harm, because `SetWindowPos` converts the value back to the same negative int, but it is changed to `int` as a cleanup.
- `WndProc`'s `WM_TIMER` case has no `break`. It falls through into `WM_ERASEBKGND` and casts the timer ID to an HDC.
- The `hwnd` parameter of `WndProc` hides the static `LayeredWindows::hwnd`, which the border window shares. The new handlers must use the parameter.
- The legacy mode draws only in `WM_ERASEBKGND`, through `DefWindowProc`'s BeginPaint. So an invalidate must ask for an erase, or the legacy mode does not repaint.
- `vncDesktop::SetBlockInputState` handles a repeated "blank on" by calling `SetBlankMonitor(0, settings->getBlankInputsOnly(), …)`. In that branch `getBlankInputsOnly()` is always false, so the call does nothing, but `blankmonitorstate` is reset. The next "on" then opens a second black window and thread. "Off" closes only one of them, and the two threads select the same cached DIB into 2 DCs.
- `EnumDisplayMonitors(NULL, NULL, …)` gives virtual-screen rects, so subtract the signed virtual origin from them. If you enumerate with the paint HDC instead, you get DC-relative rects, and subtracting the origin again is wrong.
- WIC needs COM on the calling thread. The black window runs on its own thread (`BlackWindow`), which calls `SetThreadDesktop` first. If the decode runs lazily in `WM_PAINT`, COM's hidden window stays on the thread, and the final `SetThreadDesktop(old_desktop)` fails.
- `CreateDecoderFromFilename` is wide-only, but the settings are ANSI.
- `IniFile::ReadString` always uses `""` as the default for a missing key.
- `winvnc.vcxproj` does not link Shlwapi, so the `Path*` helpers would need another library.
- With `_WIN32_WINNT` 0x0602 (`stdhdrs.h`), the Windows SDK maps `CLSID_WICImagingFactory` to the v2 CLSID, but mingw maps it to v1. Name `CLSID_WICImagingFactory1` explicitly, so both toolchains behave the same.
- `DrawText` treats `&` as an accelerator prefix unless you give `DT_NOPREFIX`.
- The window stays layered with alpha 255 and `WDA_EXCLUDEFROMCAPTURE`, so the viewer still sees the real desktop.

## Verification

winvnc has no unit test harness. Each task is gated by `make server` (the mingw cross-build from macOS) that builds and links. The Makefile compiles with `-w`, so warnings are not visible. Behaviour is verified by hand on Windows (see Post-Completion).

## Tandem

| Task | Writer | Reviewer |
|---|---|---|
| 1 | codex | claude |
| 2 | claude | codex |
| 3 | claude | codex |
| 4 | codex | claude |

## Implementation Steps

### Task 1: Blank-screen settings

Touches: server config (`winvnc/winvnc/SettingsManager.cpp`, `SettingsManager.h`).

Read the keys from the Configuration table, next to `BlankMonitorEnabled`, with the defaults in `setDefaults()`. Resolve `BlankLogo` to an absolute path, expand `\n` in `BlankText`, and parse the colours to `COLORREF` with the default used on bad input. The getters expose only the resolved values. The settings are not written back to the ini.

Traps:
- Read string keys into a temporary and apply the fallback, because `ReadString` clears a default for a missing key.
- An empty `BlankLogo` stays empty. Do not join it to the ini folder, or the new layout turns on by accident.
- Write the absolute-path test (drive letter, or a leading `\\` or `/`) without the `Path*` helpers.

- [x] the keys are read with their defaults; the getters return the resolved logo path, the text with line breaks, the `COLORREF` values, the font face and the font size
- [x] a relative `BlankLogo` resolves against the full ini folder; an absolute one stays as it is; an empty one stays empty
- [x] an invalid colour uses the default; a negative font size means automatic
- [x] `make server` builds and links

### Task 2: Black-window geometry and message fixes

Touches: server (`winvnc/winvnc/LayeredWindows.cpp`, `winvnc/winvnc/vncdesktop.cpp`).

These fixes also help the legacy mode, so they are a separate commit.

- [x] remove `WS_BORDER` from the black window, so the client area equals the virtual screen; remove the unused `AdjustWindowRect`; the virtual origin and size are `int`
- [x] `WM_TIMER` no longer falls through into `WM_ERASEBKGND`
- [x] `WM_DISPLAYCHANGE` moves the window to the new virtual-screen rect and invalidates it with an erase
- [x] a repeated "blank on" in `SetBlockInputState` really closes the black window: pass the blank-monitor flag, not `getBlankInputsOnly()`
- [x] `make server` builds and links

### Task 3: Logo and text rendering

Touches: server (`winvnc/winvnc/LayeredWindows.cpp`, `LayeredWindows.h`).

**Settings and decode in `BlackWindow`:** after `SetThreadDesktop` and before `create_black_window`, copy the blank settings. When a logo is set, do the one-time decode in one step: initialize COM as STA (`COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE`), decode, release, then uninitialize (only after `S_OK`/`S_FALSE`). After this step, no COM object stays on the thread.

**Logo decode:**
- It runs one time per process (`InitOnceExecuteOnce`), and a failure also counts as done. The callback returns TRUE on a decode failure too, so there is no retry and no log line on every blank.
- Convert the ANSI path to wide with `CP_ACP`.
- WIC decodes frame 0 with `CLSID_WICImagingFactory1`. A format converter turns it into 32bpp PBGRA, and the pixels go into a top-down DIB section that is cached in a static.
- Reject zero dimensions, and reject an image when `width * 4`, `stride * height` or the signed `BITMAPINFOHEADER` dimensions overflow their types. This is an arithmetic check, not a size limit.
- Release every interface on every branch, and delete a DIB section that a later failure leaves behind.
- If the decode fails, write a `vnclog` line with the path and the HRESULT, and continue with the text only.

**Painting:**
- **New layout on:** `WM_ERASEBKGND` returns 1, and `WM_PAINT` (BeginPaint/EndPaint) draws everything.
- **Legacy mode:** `WM_PAINT` goes to `DefWindowProc`, which validates the update region. A bare `return 0` repaints forever. `DoSDKEraseBkGnd2` stays as it is.

`WM_PAINT` fills the client area with the background colour, then does this for each monitor:
- **Font:** bold ClearType. The size is `BlankFontSize`, or 6% of the monitor height when it is 0.
- **Text:** measured first, with `DT_CALCRECT | DT_CENTER | DT_WORDBREAK | DT_NOPREFIX` in 90% of the monitor width.
- **Logo size:** the native size, made smaller (with the same aspect ratio) only to fit 80% of the width and a height of min(40% H, 90% H − text height − gap). When no positive height is left, skip the logo. Text that is still too tall clips. `windows.h` defines `min`/`max` macros in this file, so do not use bare `std::min`.
- **Layout:** the logo, a gap of 1 line height (only when a decoded logo and non-empty text both exist), then the text. The block is centred vertically, and each part is centred horizontally.
- **Drawing:** the logo with `GdiAlphaBlend`, the text with `DrawText`, using a transparent background mode and the text colour.

Fonts and memory DCs are created and deleted in each paint, with the selected objects restored before deletion.

- [x] with only `BlankText` set: the text is centred on each monitor on the background colour
- [x] with `BlankLogo` set: the logo, with alpha, is above the text, and the gap is present only when both exist
- [x] long text makes the logo smaller or removes it, and the block does not go past the monitor
- [x] a logo that does not load writes one log line one time and shows the text only
- [x] with no new keys, the legacy rendering is unchanged
- [x] `#pragma comment(lib, "windowscodecs.lib")` in `LayeredWindows.cpp`
- [x] `make server` builds and links
- ⚠️ `min`/`max` are not macros in this file: `rfbMisc.h` undefines them after `<algorithm>`. The code uses `(std::min)`/`(std::max)`, which compile with and without the macros.
- ➕ The copied settings are a `thread_local` in `LayeredWindows.cpp`, so a black-window thread that is still closing does not see the values of a new one. In `LayeredWindows.h`, `create_black_window` now returns its own local `HWND` (NULL when `CreateWindowEx` fails), not the static `hwnd` that the border window shares. On failure, `BlackWindow` skips the decode and the message loop and restores the desktop.
- ➕ When no height is left for the logo, the gap is removed too, so the text alone stays centred.
- ➕ The logo is decoded after `create_black_window`, not before it, and the window is then invalidated. A slow first decode cannot make "off" miss a window that does not exist yet. The narrower race between `CreateThread` and `CreateWindowEx` was there before this change and is not handled here.
- ➕ The cache keeps the path it was decoded from. A snapshot whose `BlankLogo` differs from it (a Properties reload after the first blank) shows the text only, until winvnc restarts. The logo and its gap need a memory DC with the logo selected in it.
- ⚠️ The paint behaviour items above are implemented but verified only by build; they are checked by hand in Post-Completion.

### Task 4: Kiosk installer ships an optional logo

Touches: installer (`installer/UltraVNC_kiosk_x64.iss`).

`installer\kiosk\logo.png` is copied to `{commonappdata}\UltraVNC` when it is present. It uses the same flags as `ultravnc.ini` (`onlyifdoesntexist uninsneveruninstall skipifsourcedoesntexist`), so a logo that an admin replaced on the kiosk stays after an upgrade. `installer/kiosk/` is gitignored input, so this repo has no ini that sets `BlankLogo`. The ini is also installed only when none exists, so an upgrade does not turn the logo on for an existing kiosk.

- [x] `[Files]` entry for the optional logo
- [x] the "Optional files" header comment lists `logo.png`, with the note that it is used only when `ultravnc.ini` sets `BlankLogo=logo.png`, and that the ini of an existing kiosk is not updated
- [x] move this plan to `docs/plans/completed/`

## Post-Completion

**Manual verification** on a Windows 10/11 VM, build 19041 or later. Turn the blank monitor on from the viewer:

1. No new keys: the stretched `background.bmp` or the built-in logo appears, as before.
2. A PNG logo with alpha and 2 lines of text: centred, no halo on the background, colours not swapped.
3. Text only, then logo only: no extra gap, and the block is centred.
4. A `BlankLogo` path that does not exist: the text shows, and the log has the error line one time.
5. 2 monitors with different resolutions, one of them to the left of or above the primary: centred on each, and no uncovered edge.
6. A resolution change while blanking is on, in the new layout and in the legacy mode: the window covers the new screen and repaints. Also rearrange the monitors so the virtual size stays the same.
7. The viewer still sees the real desktop.
8. Blanking on and off 20 times, with the baseline taken after the first cycle (the cached DIB adds one object): the GDI object count of winvnc in Task Manager stays the same, and only one black window exists at a time.
9. Text with `&` (for example "R&D") shows the ampersand.
10. Very long text: the logo gets smaller or is skipped.

Build `winvnc.vcxproj` or the CMake MSVC build on a Windows machine to check the WIC link.
