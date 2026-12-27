# Light or dark wallpapers

[owner, 2026-12-27] "Looking at these example images, I think we might need a light/dark/off mode feature for wallpapers." The design below was shown and approved ("yes").

Skifte could already match Windows' light or dark mode, by a switch. What was missing is to choose light or dark whatever Windows is set to.

## Approaches

- **One list in place of the switch: Off, Light, Dark, Match Windows** (picked).
- A second switch beside the first: the two could contradict each other.
- Recolouring a pattern to be light or dark: it would no longer be what its seed and Linjal's link give.

## What the user sees

- On the Colours page, "Light or dark wallpapers", with "Which ones Skifte picks" under it. Off is the default, and who has the switch on has Match Windows.
- Light and Dark pick only wallpapers that are so on the whole; those in between are passed over. If nothing chosen fits, the closest is taken.
- It goes for new wallpapers, favourites that come back, the screensaver, a lock screen of its own and Show another. A tile that's clicked to try it shows any lightness.
- Saving Light or Dark brings a new wallpaper soon if the one in use was chosen for the other, as Match does.

## How [call]

- `by_mode` becomes `tone`, one of `TONE_OFF`, `TONE_MATCH`, `TONE_LIGHT`, `TONE_DARK`, in that order: `by-mode` in settings.ini keeps its 0 and 1. A number out of range is Off.
- `settings_wants_dark(settings, windows_is_dark)` is asked wherever Windows' mode was, by picking, bringing back, the tray and the state's `mode`.

## Plan

1. Tests: `test_worth.c` (Light and Dark, whichever way Windows is), `test_settings.c` (range, default), the self-test, `smoke.ps1` (Dark under a light Windows).
2. `settings.[ch]`, `worth.c`, `store.c`, `desktop.c`, `tray.c`, then the list in `dialog.c`.
3. README and `docs/windows-checklist.md`; all tests, the Windows build and its size, the checks on Windows.
