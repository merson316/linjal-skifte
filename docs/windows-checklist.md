# Checks on a real PC

What the automatic checks can't see. Each line says what to do, then what should happen.

Windows may warn about an unknown publisher at the first start, because the program isn't
signed: choose "More info", then "Run anyway".

**Wallpaper**

- [ ] Start `Skifte.exe` for the first time. The settings open, and nothing changes until OK.
- [ ] Press OK. A pattern appears within a few seconds, a different one on each monitor, and the
      icon is by the clock (perhaps behind the small arrow).
- [ ] Double-click the icon. The wallpaper changes.
- [ ] Set "1 minute" and wait. It changes each minute. Set it back afterwards.
- [ ] Choose Pause. It stops changing, and the icon's tip says "paused". Next still works.
- [ ] Unplug a monitor and plug it in again. Each monitor keeps its pattern, drawn to fit.
- [ ] Turn a monitor to portrait, if you have one that turns. The pattern is drawn again to fit.

**Waiting**

- [ ] With "1 minute", run a full-screen game or film for a few minutes. The wallpaper doesn't
      change; it does once, within about a minute of leaving.
- [ ] Lock the PC (Win+L) for a few minutes. It changes once after you unlock.
- [ ] Let it sleep for longer than the interval. It changes once after it wakes.
- [ ] In Task Manager, restart Windows Explorer. The icon comes back.

**Screensaver**

- [ ] Tick "Use as my screensaver" and press OK. Windows asks for approval. "Wait time..." opens Windows' own dialog with
      Skifte chosen and a small preview running.
- [ ] Press Preview there. A pattern covers each monitor and fades to others; a key, a click or
      the mouse ends it.

**Looks and weight**

- [ ] The settings window is sharp and nothing is cut off at your text size.
- [ ] In Task Manager's Details, Skifte has under 3 MB in "Memory (private working set)" and 0 CPU.
- [ ] Tick "Start when I sign in", sign out and in. The icon is there.

**Remove** (do this last)

- [ ] With two monitors showing different pictures before the first start, each gets its own back.
- [ ] Anything you've chosen in Windows since then stays as it is.
- [ ] In the settings, choose Remove. Your earlier wallpaper and screensaver are back, the icon is
      gone, and it no longer starts at sign-in. Windows asks for approval if the screensaver was on. If you had Windows Spotlight, Skifte says that
      Windows doesn't let programs turn it on, and opens the page where you can.
- [ ] `%LOCALAPPDATA%\Skifte` is gone. One picture stays there only if it's the wallpaper you
      got back and its original file no longer exists.
