# Linjal: Skifte

Ultra-light abstract wallpapers and a matching screensaver for Windows 10 and 11.

Skifte draws a new random pattern on a schedule, at the exact resolution of each monitor. It is one
small program with nothing to install, and uses no measurable CPU while it waits. It goes online only to look
for a new version once a week, which you can turn off, and when you open a short Linjal link.

![Six of Skifte's patterns: waves, contours, colour wash, flow lines, triangles and peaks](docs/images/wallpapers.png)

## Features

- **31 patterns**, from mosaics and waves to contour maps, glowing heat maps and dithered pictures, each
  with endless variations.
- **Colours your way:** 17 colour sets, made-up colours, up to four palettes of your own (chosen, or taken from a picture), or shades of your Windows
  accent colour. If you like, dark wallpapers
  come while Windows is dark and light ones while it's light. Pattern size, brightness and colour strength can be adjusted.
- **Variety:** each new wallpaper differs in pattern and colours from the last few.
- **In step with the clock:** a change every minute to once a day. Changes wait while the PC is
  locked or its display is off, while something is full screen and, if you choose, while on battery or in Energy saver. A key
  combination of your choice changes it at any time.
- **Several monitors:** a pattern for each, the same on all, or one picture across all of them. Each can be changed, saved
  or kept by itself, and a picture of your own stays until you ask for another. Every virtual desktop can have the same wallpaper too.
- **Favourites:** keep as many as you like, and have them come back now and then, or only those. The
  gallery shows them with what your monitors showed lately.
- **No blank screens:** now and then a random pattern comes out with next to nothing to see. Skifte passes over those.
- **Dimmer at night,** if you choose, between the times you set.
- **Screensaver and lock screen:** both optional. The lock screen can match the wallpaper, as it does unless you choose
  otherwise, and the screensaver can be one picture across all monitors.
- **Save and share:** save a wallpaper in 8K or in a phone's shape, copy the picture, or copy a link that opens it on
  [Linjal](https://linjal.app/patterns), where it can be edited. Links copied from Linjal open in
  Skifte too, short ones included: Skifte asks linjal.app for the pattern once, then keeps it. A
  pattern that moves opens as a still, and margins and borders are left out.
- **Easy to undo:** Remove restores your earlier wallpaper, lock screen picture and screensaver.

![The settings window](docs/images/settings.png)

## Getting started

1. Download `Skifte.exe` from the [latest release](https://github.com/merson316/linjal-skifte/releases/latest).
2. Put it in a folder where it can stay, and start it.
3. Choose your patterns and colours, and press Save.

Skifte then lives in the notification area. Click its icon for another wallpaper, or
right-click it for everything else. In the settings, click a pattern or colours to try them in the
preview, and tick the ones you want. **Another** shows a new take on what's in the preview, and
**Random** anything you've ticked.

The program isn't code-signed, so Windows may warn that its publisher is unknown. The release lists
the file's SHA-256 checksum. From version 1.5, GitHub also vouches that the file was built from the code here:

    gh attestation verify Skifte.exe --repo merson316/linjal-skifte

**New versions.** Once a week Skifte asks GitHub which version is the newest, and tells you if yours is
older. It sends nothing about you or your PC, and downloads nothing: you get the new version yourself,
quit Skifte, and
replace `Skifte.exe` with it. Or start it from where it is: Skifte offers to use the new one instead. Turn this off under Advanced in the settings.

**Permissions.** Windows asks for an administrator's approval when the screensaver is turned on or
off, because its file is placed in `System32`. Nothing else needs it.

**Removing it.** Choose Remove under Advanced in the settings, then delete the program. If you used
Windows Spotlight, you need to turn it back on yourself, as Windows doesn't let apps do that.

## Footprint

Measured on GitHub's Windows runner by [`tests/win/smoke.ps1`](tests/win/smoke.ps1):

| | |
|---|---|
| Memory while waiting (private) | about 2 MB |
| CPU while waiting | 0 ms in 20 s |
| Drawing and saving a 3840 x 2160 wallpaper | about 0.2 to 0.5 s |
| Program size | 369 KB |

## Building

Skifte is written in C against the Win32 API and cross-compiled with mingw-w64. On Debian or Ubuntu:

    sudo apt install gcc gcc-mingw-w64-x86-64 make python3
    make -j4 test    # checks the pattern engine against Linjal's own output
    make win         # makes build/Skifte.exe

| Folder | Contents |
|---|---|
| `src/core` | The portable pattern engine and renderer |
| `src/win` | The Windows app: tray, settings, screensaver, lock screen |
| `tests` | Unit tests, reference output from Linjal, and checks that run on Windows |
| `tools` | Helpers for timing and previewing patterns |

The reference output is made with `tests/ref/setup.sh` and `make fixtures`, which need Node.js.
[`docs/following-linjal.md`](docs/following-linjal.md) describes how Skifte keeps up with Linjal.
[`docs/windows-checklist.md`](docs/windows-checklist.md) lists what to check by hand on a real PC.

## Credits

The patterns are a C port of the generator in [Linjal](https://linjal.app)
([source](https://github.com/leonlarsson/linjal)) by
[Leon San José Larsson](https://github.com/leonlarsson), used with the author's permission.

## Licence

**What you make is yours.** The wallpapers and pictures you make with Skifte belong to you. Use them
for anything, commercial work included, with no credit needed.

**The code** has the same licence as Linjal, the [PolyForm Noncommercial License 1.0.0](LICENSE.md). You may
use, study, change and share it for any noncommercial purpose, as long as you pass on the licence and
its `Required Notice` lines. Selling it, or a version of it, needs the permission of both authors.

**The name** Linjal belongs to its author. One file is based on code from V8 and Python, which has
[its own licence](THIRD-PARTY-NOTICES.md).
