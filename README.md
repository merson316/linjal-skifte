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
