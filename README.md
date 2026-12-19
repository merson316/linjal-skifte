# Skifte

Ultra-light abstract wallpapers for Windows. A small tray app draws a new random
pattern on a schedule, and the same program is a screensaver. It makes no network
connections and needs nothing but Windows 10 or 11 (x64).

The patterns are a C port of the generator in [Linjal](https://linjal.app/patterns)
([source](https://github.com/leonlarsson/linjal)) by Leon San José Larsson, used with
the author's permission.

**This repo must stay private, without public releases, until Linjal has a licence that
allows sharing.**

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

Drawing one 3840 x 2160 picture on a Raspberry Pi 5 (`build/bench`): 0.04 to 0.27 s.
