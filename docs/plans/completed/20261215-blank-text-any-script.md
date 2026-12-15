# Blank-screen text in any script (Arabic)

## Overview

The blank-screen text from `docs/plans/completed/20261214-blank-screen-logo-text.md` is ANSI only. `BlankText` is read with `GetPrivateProfileStringA` and drawn with `DrawTextA`, so Arabic text is lost unless the system code page of the kiosk is Arabic. A kiosk needs Arabic text, and also bilingual text (an English line and an Arabic line).

A new `[admin]` key, `BlankTextFile`, names a UTF-8 text file. winvnc keeps the text as UTF-16 from the settings to the paint code, and draws it with `DrawTextW`, line by line. Each line takes its reading direction from its first strong letter. `BlankText` stays for simple Latin text.

## Decisions

- **The text is in a separate UTF-8 file, not in `ultravnc.ini`.** The ini stays ASCII. A UTF-8 BOM is permitted, and the real line breaks in the file are the line breaks on the screen, so no `\n` escapes are necessary. These choices were ruled out:
  - UTF-8 `BlankText` in the ini. A UTF-8 BOM breaks the first line for the Windows profile API, and line breaks need `\n` escapes.
  - A UTF-16 `ultravnc.ini`. The admin must convert the whole file and keep it in that format.
  - A new config format. `uvnc_settings`, `setpasswd` and the installer also use the ini.
- **When `BlankTextFile` is set, it replaces `BlankText`.** A file that is missing or bad shows no text, and winvnc does not fall back to `BlankText`. The layout stays on, so the screen shows the background colour and any logo, not the legacy `background.bmp`.
- **The direction is automatic for each line.** The first strong letter of a line sets RTL (`DT_RTLREADING`) or LTR. Digits and neutral characters are skipped, and a line with no strong letter is LTR. A per-text detection and a config key were ruled out, because a bilingual file must show both lines correctly.
- **The text is wide from end to end.** `SettingsManager` stores `wchar_t`, and `LayeredWindows` uses `CreateFontW` and `DrawTextW`. Two options were ruled out:
  - UTF-8 bytes in the existing `char` buffer. `BlankText` would need an ACP→UTF-8→UTF-16 round trip.
  - DirectWrite or Uniscribe. `DrawTextW` already does the Arabic shaping and the bidi inside a line, and this layout has only centred lines.
- **The font fallback is best effort.** The default font, Segoe UI, has Arabic glyphs. A `BlankFont` with Latin glyphs only depends on the Windows fallback.
- **The installer ships an optional `blank.txt`**, the same way as `logo.png`.
- **No lock for a reload.** A reload can run while a black window copies the blank settings. This stays a data race, and it is accepted. A lock for the text and flag only, and a lock for the whole blank group, were ruled out. These rules limit the effect of the race:
  - `SettingsManager::load` builds the text and the resolved logo path in local buffers before it copies each one into its member. It writes no intermediate value into a member: not an empty text before the file I/O, and not the directory-only step of the path resolver.
  - `LoadBlankLayout` copies the fixed-size text buffer and the fixed-size logo-path buffer, and writes the terminator into the last slot of each. It does not use `wcscpy_s` or `strcpy_s` for them.
  - A value that changed in this reload can reach a racing reader as old, new or mixed. A mixed logo path may fail to decode. If that happens on the first blank of the process, the logo stays missing until winvnc restarts, because the decode runs one time for each process.
- **No security hardening.** This is the same decision as in the predecessor plan, for a controlled kiosk. winvnc runs as SYSTEM and reads a file that the admin chose. The installer trust check `IsSharedConfigDirTrusted` does not cover `blank.txt`. This is accepted.
- **Out of scope:** a lone `\r` as a line break, characters outside the BMP for the direction detection (`GetStringTypeW` has limited coverage there), and a UI in the Properties dialog.

## Configuration

This key is new in the `[admin]` section of `ultravnc.ini`:

| Key | Format | Default |
|---|---|---|
| `BlankTextFile` | file path to a UTF-8 text file (BOM optional, LF or CRLF), at most 16 KiB | empty |

- A relative path resolves against the ini folder, in the same way as `BlankLogo`.
- When the key is not empty, the file is the only text source, and `BlankText` is ignored.
- The layout is on when `BlankLogo`, the text or `BlankTextFile` is not empty.

## Non-obvious facts from discovery

- `PropertiesDialog::UpdateServer` calls `settings->load()` while the server runs. `BlackWindow` → `LoadBlankLayout` reads the blank settings through separate getters, without a lock. `LoadBlankLayout` is the only consumer of these getters. `SettingsManager::save` and `uvnc_settings` write only the blank on/off switches.
- From the Properties dialog, the reload runs only when the dialog closes: `ShowDialog` calls `UpdateServer` after `DialogBoxParam` returns, and `onApply` only calls `save()`. `vncMenu::WndProc` also calls `UpdateServer` when the user name changes.
- The first `load()` runs from `SettingsManager::Initialize` in `WinMain`, before `WinVNCAppMain` sets up logging, and `VNCLog::Print` drops the message. A second `load()` comes after the logging setup: `vncmenu` → `PropertiesDialog::Init` → `UpdateServer`. So a file error is in the log, but not one time for each start.
- The service child runs with winlogon's SYSTEM token (`UltraVNCService.cpp`, `GetSessionUserTokenWin`). The installer's `SecureSharedConfigDir` gives SYSTEM full access to `ProgramData\UltraVNC`.
- `MultiByteToWideChar` with an explicit byte count adds no terminator. 16,384 bytes of ASCII become 16,384 `wchar_t`, so the wide buffers need one more slot.
- The `CT_CTYPE2` values from `GetStringTypeW` are enumerated values, not bit flags (`C2_EUROPENUMBER` is 3). Compare them with `==`.
- `DT_CALCRECT` changes `right`. Reset the rect width before each line that is measured.
- `DrawTextW` gives zero height for an empty string. An intentional empty line inside the text needs `tmHeight`.
- `sizeof(m_pref_BlankText)` is used today for the ini scratch buffer. When the member is widened to 16,384 + 1 `wchar_t`, this value becomes 32,770 bytes. Keep the 4096-byte `char` scratch buffer, and use `_countof` for the wide buffers.
- A mingw probe showed that a `thread_local` of about 32 KB compiles and links through emutls, so `BlankLayout` stays `thread_local`.
- `CreateFontW`, `GetTextMetricsW`, `DrawTextW` and `GetStringTypeW` compile in this ANSI mingw build, with no `UNICODE` define.

## Verification

winvnc has no unit test harness. The gate for each task is `make server` (the mingw cross-build from macOS): it must build and link. The behaviour is verified by hand on Windows (see Post-Completion).

## Tandem

| Task | Writer | Reviewer |
|---|---|---|
| 1 | claude | codex |
| 2 | claude | codex |
| 3 | codex | claude |

## Implementation Steps

### Task 1: Wide blank text and `BlankTextFile`

Touches: server config (`winvnc/winvnc/SettingsManager.cpp`, `SettingsManager.h`), server (`winvnc/winvnc/LayeredWindows.cpp`).

**Settings.** `m_pref_BlankText` becomes `wchar_t` with a capacity of 16,384 + 1. The capacity is a constant in `SettingsManager.h`, which `BlankLayout.text` also uses. `ResolveBlankLogo` becomes a common path resolver for `BlankLogo` and `BlankTextFile`. The "file is set" flag comes from the raw key value, not from the resolved path, and `setDefaults()` sets it to false (the blank section of `load()` is not compiled under `SC_20`). A file is rejected, with one `vnclog` call for each failed load (the call in the first load is dropped, see Non-obvious facts), when its path cannot be resolved, or when it is missing, cannot be read, is larger than 16 KiB, or contains a zero byte. It is rejected, not cut, so the text never stops in the middle of a UTF-8 sequence. Then:
- Remove a leading UTF-8 BOM.
- Zero bytes after the BOM means empty text.
- Convert with `MultiByteToWideChar(CP_UTF8, 0, …)`, so bad bytes become U+FFFD, and write the terminator explicitly.
- Remove every `\r`, and remove one final `\n`.

Without the key, `BlankText` is read as today, `\n` is expanded, and the result is converted with `CP_ACP`.

**Reload.** `load()` builds the new text and the resolved `BlankLogo` path in local buffers and copies them into the members at the end, with no lock (see Decisions).

**Rendering, minimum.** `LoadBlankLayout` copies the whole text and logo-path buffers and terminates the last slot of each. It converts `BlankFont` to wide with `CP_ACP`, and the layout turns on also when the file flag is set. `PaintBlankMonitor` uses `CreateFontW`, `TEXTMETRICW`/`GetTextMetricsW`, and `DrawTextW` for both the measure and the paint, for the whole text with the current flags. After this task, Arabic text shows and joins; Task 2 corrects the direction.

- [x] `BlankTextFile` is read and resolved like `BlankLogo`. When it is set, it replaces `BlankText`.
- [x] A file that cannot be resolved, is missing or unreadable, is larger than 16 KiB, or contains a zero byte gives empty text and one `vnclog` call for each failed load. A BOM-only or empty file gives empty text and no log line.
- [x] A file of exactly 16,384 bytes fits, and its terminator is correct.
- [x] `SettingsManager::load` builds the text and the logo path locally before it copies each one into its member. `LoadBlankLayout` copies the fixed-size text and logo-path buffers and terminates the last slot of each.
- [x] A failed `BlankTextFile` with no logo shows the background colour, not the legacy bitmap.
- [x] Latin `BlankText` renders as before.
- [x] `make server` builds and links.

### Task 2: Per-line drawing with automatic direction

Touches: server (`winvnc/winvnc/LayeredWindows.cpp`).

`PaintBlankMonitor` splits the text on `\n`. It measures and draws each logical line with its own `DrawTextW` call, and passes the whole line in its stored order. For each line, `GetStringTypeW(CT_CTYPE2)` sets the direction: `C2_RIGHTTOLEFT` before any `C2_LEFTTORIGHT` adds `DT_RTLREADING`. The measure and the draw use the same flags (`DT_CENTER | DT_WORDBREAK | DT_NOPREFIX`, plus `DT_RTLREADING` for an RTL line), and the measure adds `DT_CALCRECT`. The rect starts at 90% of the monitor width for each line. An empty line inside the text gets `tmHeight`. The sum of the line heights replaces the old text height for the logo size and the gap. `hasText` means that at least one line is not empty, so a file with only line breaks adds no rows and no gap.

If manual case 2 shows LTR order on an RTL line, wrap the RTL line in U+202B…U+202C (RLE…PDF) for that call. Do not add a config key. Each line is drawn at the running top, and the existing clip at the bottom of the monitor stays.

- [x] Each line gets the direction of its first strong letter. Digits and neutral characters are skipped, and the default is LTR.
- [x] Intentional empty lines show as blank rows. No extra row appears at the end. A text with only line breaks counts as no text.
  - ➕ The legacy `BlankText` path also removes one final `\n` after the escape expansion, in `SettingsManager.cpp`, so a trailing `\n` escape adds no row (agreed in the task 2 review).
  - ➕ A `BlankText` that is only `\n` keeps it, so the layout stays on and shows the background colour as before (revmux round 1).
- ⚠️ Direction and non-ASCII decimal digits (revmux round 1, item 6). Codex: a digit such as Devanagari U+0966–U+096F has bidi class L, so it sets LTR before a later Arabic letter. The plan says to skip digits, so skip `C1_DIGIT` (CT_CTYPE1) before the CT_CTYPE2 test, and add a manual case. Claude: kept as is. The rule copies the paragraph rule of the Unicode bidi algorithm (P2), where those digits are strong L, and `DrawTextW`'s own bidi treats them as L too. "Digits are skipped" refers to the weak classes (European and Arabic numbers), which CT_CTYPE2 already skips. Settled as the writer's call after one counter.
- [x] The logo size, the gap and the vertical centring use the total height of the lines.
- [x] `make server` builds and links.

### Task 3: Installer ships an optional `blank.txt`

Touches: installer (`installer/UltraVNC_raden_x64.iss`).

Gate: `make installer` on a Windows machine, with `installer\raden\blank.txt` and without it (`make server` does not build the `.iss`).

`installer\raden\blank.txt` is installed to `{commonappdata}\UltraVNC` when it is present. It uses the same flags as `logo.png` (`onlyifdoesntexist uninsneveruninstall skipifsourcedoesntexist`), so a file that an admin changed on the kiosk stays after an upgrade. `installer/raden/` is gitignored input.

- [x] A `[Files]` entry for the optional `blank.txt`.
- [x] The "Optional files" header comment lists `blank.txt`: a UTF-8 file, used only when `ultravnc.ini` sets `BlankTextFile=blank.txt`, and an upgrade keeps the existing file. The header is the reference for the key, as it is for `BlankLogo`.
- [ ] `make installer` builds with and without `installer\raden\blank.txt`.
  - Windows verification is pending. `make installer SIGNTOOL=` reached the Inno Setup step on macOS, where `ISCC.exe` was unavailable.
- [x] Move this plan to `docs/plans/completed/` after the branch review.

## Post-Completion

**Manual verification** on a Windows 10/11 VM, build 19041 or later, with winvnc as the normal service child. Turn on file logging for the log checks: set `DebugMode` to the file mode, `DebugLevel` to 1 or higher, and `path` to a folder that can be written. Unless a case says otherwise, the ini sets `BlankTextFile=blank.txt` (relative) and an obvious sentinel in `BlankText`. Turn the blank monitor on from the viewer.

Text and direction:

1. A UTF-8 file with a BOM and CRLF line ends: an English line, an empty line, an Arabic line, a line with `R&D`, and a line with a literal `\n`. The Arabic letters join, and each line is centred. The blank row shows, `&` shows, and `\n` shows as typed. The sentinel does not show.
2. The line `123 — مرحباً (PC 42)!`. The number and the brackets are in the correct RTL positions.
3. A long Arabic line that wraps on a narrow monitor (Segoe UI). A wrapped row starts with digits, or with Latin text and punctuation, and an English line follows. Each row keeps the direction of its line.
4. A file with invalid UTF-8 bytes. The bad bytes show as U+FFFD, and the other text shows.
5. `BlankFont` set to a font with Latin glyphs only, and Arabic text. Record the Windows fallback result in the installer header comment.

Errors and limits:

6. `BlankTextFile` points to a file that does not exist, and no logo is set. Only the background colour shows: not the sentinel, and not the legacy bitmap. The error is in the log after startup.
7. An empty file and a BOM-only file. The background colour only, and no log line.
8. A file of exactly 16,384 bytes (ASCII, no BOM, no final LF) loads with no log line, and its start shows. A file of 16,385 bytes is rejected and logged. A file with a zero byte is rejected and logged.
9. Only Latin `BlankText`, without `BlankTextFile`: the same result as before. Here `\n` is a line break and `&` shows.

Layout (Task 2 rewrites the height and the logo sizing):

10. A logo and a BOM-less LF file with a final LF and an empty middle line. The gap is between the logo and the text, the block is centred, and no extra row is at the end.
11. Long multi-line text with a logo. The logo gets smaller or is skipped, and the block does not go past the monitor.
12. 2 monitors with different resolutions: the text is centred on each.
13. Blanking on and off 20 times, with the baseline taken after the first cycle. The GDI object count of winvnc stays the same.

Reload and installer:

14. Change `blank.txt` while the screen is blanked, then close the tray Properties dialog with OK. The current blank keeps the old text. Turn blanking off and on: the new text shows.
15. A fresh install with `installer\raden\blank.txt` copies it to `ProgramData\UltraVNC`. After an admin changes that file, an upgrade and an uninstall keep the changed file.
