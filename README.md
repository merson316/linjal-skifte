# Skifte

Ultra-light abstract wallpapers for Windows. A small tray app draws a new random
pattern on a schedule, and the same program is a screensaver. It makes no network
connections and needs nothing but Windows 10 or 11 (x64).

The patterns are a C port of the generator in [Linjal](https://linjal.app/patterns)
([source](https://github.com/leonlarsson/linjal)) by Leon San José Larsson, used with
the author's permission.

**This repo must stay private, without public releases, until Linjal has a licence that
allows sharing.**

## Using it

Put `Skifte.exe` in a folder where it can stay (not inside the zip) and start it. Double-click its
icon for another wallpaper. Right-click it to go back to the previous one, save the picture, copy a
link to it, change how often it changes, pause, or open the settings.

Saved pictures are drawn again in 8K (7680 pixels on the longer side, in the monitor's shape) and go
to `Pictures\Skifte`. A link opens the pattern on [Linjal's own page](https://linjal.app/patterns),
where it can be changed and downloaded. The pattern is in the link itself: Skifte sends nothing, and
the link doesn't expire. With different patterns on several monitors you get one of each.

The settings show a preview of what you choose: which of the 29 patterns, which colours (also made
up, four of your own, or shades of Windows' accent colour), when it changes, the screensaver, and under Advanced the size, brightness and colour
strength. The window is light or dark as Windows is.

Windows asks for an administrator's approval when the screensaver is turned on or off, as its file
goes with Windows' own in `System32`; nothing else needs that. Remove, under Advanced, puts
everything back; then delete the file.

## Building (Debian)

    sudo apt install gcc gcc-mingw-w64-x86-64 make python3
    make -j4 test    # the pattern engine, checked against Linjal's own output
    make win         # build/Skifte.exe

`tests/ref/setup.sh` and `make fixtures` make the reference output again (needs Node).

`tests/look/compare.py` draws the same seeds with Linjal's own canvas code and puts them
beside ours. They match, but for two things that are random in Linjal itself: how much each
mesh cell strays from its neighbours, and how splinters are put together, which depends on
the browser's version.

## Measured

On GitHub's Windows runner (`tests/win/smoke.ps1`) unless it says otherwise:

| | Target | Measured |
|---|---|---|
| Tray, private memory | under 3 MB | 1.7 MB |
| Tray, CPU while waiting | none | 0 ms in 20 s |
| Drawing and saving one 3840 x 2160 wallpaper | under 1 s | 0.14 to 0.52 s, by kind |
| Drawing alone, on a Raspberry Pi 5 (`build/bench`) | | 0.04 to 0.27 s |
| Screensaver between fades | | 0 ms CPU in 5 s |
| Program size | under 500 KB | 187 KB |

Windows also counts about 10 MB of its own shared libraries in the tray's working set.

`docs/windows-checklist.md` lists what has to be looked at on a real PC.
