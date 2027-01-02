# Linjal: Skifte

Ultra-light abstract wallpapers and a matching screensaver for Windows 10 and 11.

Skifte draws a new random pattern on a schedule, at the exact resolution of each monitor. It is one
small program with nothing to install, and uses no measurable CPU while it waits. It goes online only to look
for a new version once a week, which you can turn off, and when you open a short Linjal link.

![Six of Skifte's patterns: waves, contours, colour wash, flow lines, triangles and peaks](docs/images/wallpapers.png)

## Features

- **64 patterns**, including metro maps, mid-century shapes, spirals of petals, marbled paper, wireframe objects, black holes, carved landscapes, folded paper screens, threads of light, maps of sixteen kinds, growing coral, circuit boards, Turing's mazes and spots, posters of one bold figure, sheets of drawn instruments, pictures typed in characters, glass bubbles lit along their rims, rainbow light bars, misprinted line figures, botanical prints, pixel-art landscapes, old tube screens, isometric cities, engraved scenes, banknote guilloche, mosaics, waves, op art, mountain ridges, woven cloth, sashiko stitching, heat maps and industrial signs.
- **Colours:** 17 colour sets, random colours, your Windows accent colour, and four palettes of your own. You can
  get a palette from a picture. Many patterns also have colours of their own, which you can keep on whichever sets you choose. Pattern size, brightness and colour strength can be adjusted.
- **Schedule:** change the wallpaper every minute, once a day or anything between. Changes wait while the PC is locked, the
  display is off or an app is full screen. They can also wait on battery or in Energy saver.
- **Shortcut:** change the wallpaper from any app.
- **Light or dark:** have only light or only dark wallpapers, or match the Windows mode, and dim them at night.
- **Multiple monitors:** a different pattern on each, the same on all, or one picture across them. You can also change
  one monitor at a time. All virtual desktops can share the same wallpaper.
- **Favourites:** save the ones you like and have them shown again.
- **Screensaver and lock screen:** both optional.
- **Create:** make wallpapers of any pattern in any colours, for one monitor, all of them or a phone.
- **Save and share:** right-click any picture in the settings to save it, copy it, or copy a link that opens it on
  [Linjal](https://linjal.app/patterns). Links copied from Linjal open in Skifte too, without animation, margins, borders or finishes.
- **Easy to remove:** Remove restores your previous wallpaper, lock screen and screensaver.

![The settings window](docs/images/settings.png)

## Getting started

1. Download `Skifte.exe` from the [latest release](https://github.com/merson316/linjal-skifte/releases/latest).
2. Move it to a permanent folder and start it.
3. Choose your patterns and colours, and press Save.

Skifte runs in the notification area. Click its icon for the next wallpaper, or right-click it for more
options. In the settings, click the patterns and colours you want to use. The top left shows what's on the desktop: with
several monitors, click it for the next one. On the **Create** page you can make a wallpaper yourself: choose a pattern, colours and
what it's for, press **Generate** until you like it, and set it or save it.

The program isn't code-signed, so Windows may warn that its publisher is unknown. The release lists
the file's SHA-256 checksum. From version 1.5, you can also check that GitHub built the file from this code:

    gh attestation verify Skifte.exe --repo merson316/linjal-skifte

**Updates.** Skifte checks GitHub for a new version once a week and tells you if there is one. It sends nothing about you
or your PC, and doesn't download anything. To update, download the new `Skifte.exe` and start it. It offers to replace
the one that's running. You can turn the check off under Advanced.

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
| Drawing and saving a 3840 x 2160 wallpaper | mostly 0.2 to 0.5 s, up to about 2 s for Weave, Guilloche and Carved, and 1 to 5 s for Marbling |
| Program size | 1,825 KB |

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

**The name** Linjal belongs to its author. Parts are based on code from V8, Python and Sun's fdlibm, which have
[their own licences](THIRD-PARTY-NOTICES.md).
