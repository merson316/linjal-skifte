# Skifte: design

"Skifte" is a working name (Swedish for "change"). Status: built, and released as 1.0.

Each point is marked **[owner]** if the owner said it, or **[call]** if it is a proposal they can overrule.

## Intent

- [owner] An ultra-light Windows background and screensaver app that shows random wallpapers like those from https://linjal.app/patterns, with basic settings such as rotation time.
- [owner] Resource usage is the key criterion.
- [owner] It is for the owner's own Windows PC now. They would like to share it later.

## Goals

1. Change the desktop wallpaper to a new random pattern on a schedule.
2. Act as a Windows screensaver with the same patterns.
3. Use almost nothing while idle.
4. Produce patterns that look like Linjal's.

## Non-goals

- Mac, Linux, phones; an installer, auto-update, code signing.
- Linjal's editor, templates, grid mode, grain, animation, or opening Linjal links.
- Downloading anything. The app makes no network connections.

## Anti-goals (failure even if it works)

- A bundled browser, web view, .NET or other runtime.
- Memory that stays high after a wallpaper has been drawn.
- Interrupting a game, film or presentation.
- Linjal's code or a port of it becoming public before its author has licensed it.

## Constraints

- [owner] Linjal's author has given the owner permission to use the code. The repo https://github.com/leonlarsson/linjal has no licence, so this project was private at first. [owner, 2026-12-20] It's public now that Linjal's author is a collaborator. Both now have the PolyForm Noncommercial License 1.0.0. The README credits Linjal.
- [call] Windows 10 and 11, x64.
- Development is on a Raspberry Pi 5 (arm64 Debian 13), which cannot run the Windows program. It has gcc and Node. The Windows PC is not reachable from it at the time of writing, so the owner runs the program and reports back.

## Approaches

| | Approach | Trade-off |
|---|---|---|
| A | Task Scheduler starts the program per change; nothing resident | Zero idle cost; no tray icon; 1-minute minimum |
| **B** | **Native tray app, also the screensaver** | **Next and Pause one click away; a small process always runs** |
| C | Linjal's code in a hidden web view | Exact output; 100 MB or more while drawing (estimate) |

[owner] picked B, for personal use for now. With the author's permission, the pattern code is a port of Linjal's instead of an original lookalike.

## How it is built

[call] One C program using only the Win32 API, cross-compiled on the Pi with mingw-w64 (needs `apt install`). One portable `.exe`, no dependencies beyond Windows.

The same file runs in four modes:

| Mode | Started by | Life |
|---|---|---|
| Tray | user or sign-in | resident, one instance |
| Render | the tray process | draws, saves the images, sets the wallpaper, exits |
| Settings | tray menu, screensaver dialog (`/c`) | until closed |
| Screensaver | Windows (`/s`, preview `/p`) | until input |

Rendering in a short-lived child process returns all drawing memory to Windows. The tray process never loads the drawing buffers or the COM libraries that `IDesktopWallpaper` needs.

### Pattern core

Portable C with no Windows calls, so it can be built and tested on the Pi.

- Ported from Linjal's `src/doc/patterns.ts`: the seeded random generator, `randomPattern`, `randomColors`, the 12 colour sets and all 15 kinds (triangles, shards, splinters, squares, hexagons, stripes, rays, waves, peaks, steps, bubbles, rings, dots, blobs, wash), plus facet shading from `facets.ts`, gradient sampling, and the colour mixing in `color.ts`.
- Also ported: the order in which `topology.ts` finds cells (it decides which cell gets which colour in "palette" colouring) and the line chaining in `displayList.ts` (it places dashes and dots).
- Bubbles and dots have no backdrop of their own, so Linjal's default background `#07080b` is drawn first.
- Every mesh cell ends up one flat colour, even with a linear, radial, conic or spiral gradient. The renderer therefore needs only: anti-aliased solid polygons (curves flattened), solid/dashed/dotted lines, opacity, and radial fades for wash.
- It is a small software renderer. Direct2D is avoided because it loads graphics driver code.
- Adjacent cells must not show hairline gaps.
- Patterns are laid out in a space 1080 units on the short side, then scaled to the screen, so a 4K screen shows the same density as 1080p. Drawn at native pixels.
- Fidelity: the same seed gives the same kind, colours, settings and geometry as Linjal. The slight per-cell colour variation differs, because Linjal takes it from random ids. Here it comes from the seed and cell index, so a seed always gives the same picture. The reference is Linjal under V8 (Node, Chrome), because splinters are shuffled by the engine's own sort. Coordinates may differ by a small rounding tolerance.

### Wallpaper

- Set per monitor through `IDesktopWallpaper`. Images go in `%LOCALAPPDATA%\Skifte`; only the current set is kept.
- [call] Each monitor gets its own pattern. Monitor or resolution changes trigger a redraw of the same patterns.
- The change is skipped while a full-screen app or presentation is running or the session is locked, and happens once afterwards. Windows does not announce the end of a full-screen app, so [call] the app checks once a minute, only while a change is waiting.
- If the time passed while the PC slept, one change happens after waking.
- If rendering or setting fails, the current wallpaper stays, and the next try is at the next interval.

### Screensaver

- A pattern on each monitor, fading for about 1 second to a new one at the interval. No motion in between, so almost no work between fades.
- Exits on key, click or clear mouse movement. Supports the preview in Windows' dialog.
- Works whether or not the tray app is running.
- Windows controls the wait time and the sign-in requirement. Settings has a button that opens that dialog.

### Tray menu

    Next wallpaper
    Pause / Resume
    Settings...
    Quit

Double-clicking the icon is "Next wallpaper".

### Settings

A plain native dialog that follows the system font and scaling:

    +- Skifte ---------------------------------+
    | Change wallpaper every   [ 1 hour     v] |
    | Screensaver changes every [ 30 seconds v]|
    |                                          |
    | Patterns      [x] Triangles [x] Shards   |
    |               ... 15 in all              |
    | Colours       [x] Dusk  [x] Deep sea     |
    |               ... 12 in all              |
    |               [ ] Made-up colours        |
    |                                          |
    | [ ] Start when I sign in                 |
    | [ ] Use as my screensaver  [Wait time...]|
    |                                          |
    | [Remove...]               [OK] [Cancel]  |
    +------------------------------------------+

- Wallpaper interval: 1, 5, 15, 30 minutes; 1, 4, 12 hours; 1 day. Default 1 hour.
- Screensaver interval: 10, 30 seconds; 1, 5 minutes. Default 30 seconds.
- All patterns and colour sets are on by default, "Made-up colours" off. At least one of each must stay on.
- With everything on and made-up colours off, choices match Linjal's `randomPattern`. Otherwise a seed is redrawn until its kind and colour set are allowed. With made-up colours on, they count as one more colour set.
- "Start when I sign in" is off until ticked.
- [call] The dialog opens on first run. Nothing changes until OK, which applies a wallpaper at once. Cancel on first run quits.
- "Use as my screensaver" copies the program to `System32\Skifte.scr`, beside Windows' own screensavers, and chooses it for this user only. Unticking restores the previous screensaver and deletes the copy. A newer `.exe` replaces the copy the next time OK is pressed. [owner, 2026-12-20] Windows asks for an administrator's approval each time the file is written or deleted. It was in the data folder at first, where any program could have replaced it and where Defender took it for malware.
- [call] Before the first change, the app copies the current picture for each monitor and notes its position setting, background colour, slideshow folder and screensaver.
- "Remove" confirms, then restores those, removes the sign-in entry and the data folder, and quits. The user deletes the `.exe`. Windows has no documented way to switch Spotlight back on, so if Spotlight was in use, Remove says so and opens the Windows background settings.
- Settings are stored in an INI file in the data folder. Only the screensaver's file needs an administrator's approval.

## Resource targets

[call] These are targets to measure on the owner's PC, not promises.

| | Target |
|---|---|
| Tray process, private memory | under 3 MB |
| Tray process, CPU between changes | none measurable; one timer, no polling except the once-a-minute check while a change is waiting |
| Drawing one 4K wallpaper | under 1 second |
| Program size | under 500 KB |

If a target is missed, report the number to the owner before accepting it.

## Testing

- On the Pi: compare the C core with Linjal's TypeScript for many seeds (settings and geometry), check every kind at several screen shapes, run with memory checkers, and compare images by eye.
- [call] On a GitHub Actions Windows runner in the private repo: build, start each mode, and check memory and drawing time.
- On the Windows PC, by the owner with a short checklist: wallpaper change, several monitors, sleep/wake, full-screen app, screensaver and preview, Remove, and the resource targets.

## Left to the builder

Image format and avoiding visible banding, polygon algorithm, file layout, the icon (original, not Linjal's), build system, how monitors are matched to images, and command names for internal modes.
