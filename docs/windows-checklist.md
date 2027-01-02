# Checks on a real PC

What the automatic checks can't see. Each line says what to do, then what should happen.

Windows may warn about an unknown publisher at the first start, because the program isn't
signed: choose "More info", then "Run anyway".

**Wallpaper**

- [ ] Start `Skifte.exe` for the first time. The settings open, and nothing changes until Save.
- [ ] Press Save. The window stays open, and the pattern at the top left appears within a few seconds, on every monitor, and
      the icon is by the clock (perhaps behind the small arrow).
- [ ] Click the icon. The wallpaper changes, to a different one on each monitor. A double click changes it once too.
- [ ] Choose "Copy picture", and paste it into Paint or a chat. It's as large as the main monitor.
- [ ] Turn on "Same on all virtual desktops", make a second desktop (Win+Ctrl+D) and change the wallpaper. Switch
      between the two: within about a second both show the newest one.
- [ ] Choose "Match Windows" under "Light or dark wallpapers", save, and switch Windows to dark. A dark wallpaper comes within
      a few seconds, and a light one when you switch back.
- [ ] Choose "Light" there under a dark Windows and save. A light wallpaper comes within a few seconds.
- [ ] Choose "Energy saver" under "Pause to save power" and turn Energy saver on. The menu says that changes wait.
- [ ] Right-click the icon. The menu is dark if Windows is. Previous brings the last one back; Save
      picture opens `Pictures\Skifte` with an 8K copy.
- [ ] Choose "Copy link". A note says it's copied; pasted in a browser, it opens the same
      pattern on linjal.app.
- [ ] Set "1 minute" and wait. It changes each minute. Set it back afterwards.
- [ ] Choose Pause. It stops changing, and the icon's tip says "paused". Next still works.
- [ ] Unplug a monitor and plug it in again. Each monitor keeps its pattern, drawn to fit.
- [ ] Turn a monitor to portrait, if you have one that turns. The pattern is drawn again to fit.

**Waiting**

- [ ] With "1 minute", run a full-screen game or film for a few minutes. The wallpaper doesn't
      change; it does once, within about a minute of leaving.
- [ ] Lock the PC (Win+L) for a few minutes. It changes once after you unlock.
- [ ] Set it to 5 minutes. It changes at :00, :05, :10 and so on.
- [ ] Let it sleep for longer than the interval. It changes once after it wakes.
- [ ] In Task Manager, restart Windows Explorer. The icon comes back.

**Screensaver**

- [ ] Turn on "Use as screensaver" and press Save. Windows asks for approval. "Screensaver settings"
      opens Windows' own dialog with Skifte chosen and a small preview running.
- [ ] With two monitors, turn on "Span all monitors": it goes on from one to the next.
- [ ] Press Preview there. A pattern covers each monitor and fades to others; a key, a click or
      the mouse ends it.

**Settings window**

- [ ] After updating from an earlier version, the wallpaper stays as it was, and Previous still goes back.
- [ ] Click a pattern or colours: it's ticked or unticked, and the top left keeps showing the desktop. Right-click one: it opens in Create.
- [ ] With two monitors, click the picture at the top left: it shows the other's, with its name. "Next wallpaper", the arrow
      and the heart are for that one.
- [ ] Under Create, choose each monitor, All monitors and Phone: the preview has its shape. "Set as wallpaper" changes only that monitor,
      or puts one picture across all. It's greyed for Phone. "Save picture" has that size too.
- [ ] Open the lists of patterns and colours there, in light and dark, with the mouse and with the keyboard. Each has a picture, and the arrows skip the headings.
- [ ] The ticks under them turn what's shown on or off, here and on its own page.
- [ ] After an update from 1.3 with every pattern ticked, Heat map and Dither are ticked, and marked New until
      they're clicked or created.
- [ ] Under Colours, leave only one set ticked, turn on "Always use patterns' own colours" and save. Next wallpaper shows Map and City in colours of
      their own, and patterns without any in the set's. Clear the sets too: it can be saved, says "Other patterns use a random set.", and patterns without any of their own come in any set.
- [ ] Under Colours, click "Your colours 2", then "Get colours from a picture..." and choose a photo. The four swatches
      and the tile get its colours, and the first palette stays.
- [ ] Right-click the preview under Create with a brightness that isn't saved, and choose Save picture: it's as bright as the preview.
- [ ] Right-click a picture in the gallery. Save picture, Copy picture and Copy link are for that one, not the wallpaper.
- [ ] Set Windows' text size (Accessibility) to 150%. The whole window grows, up to what the screen has room for.
- [ ] Scroll the patterns with the wheel, by dragging the thin bar and with Tab. Nothing is clicked by
      scrolling, and the tick's corner looks right when the mouse is over it.
- [ ] Copy a short link (linjal.app/p/…) on Linjal, and choose Open copied Linjal link. Its pattern
      shows. Unplug the network and try another: a message says linjal.app couldn't be reached.
- [ ] In `%LOCALAPPDATA%\Skifte\state.ini`, put `update=99.0` under `[state]`. The tray's menu has "Get Skifte
      99.0", and so does the bottom left of the settings. Both open the releases page. With "Check for
      updates" off and saved, both are gone.
- [ ] The line about Linjal at the bottom left opens its page on GitHub.
- [ ] Change Windows between light and dark while it's open. It follows.
- [ ] With Tab, the arrows and Space everything can be reached and chosen, and you see where you are.
- [ ] Drag it to a monitor with another scaling, if you have one. It changes size once, smoothly.
- [ ] On a laptop, choose "On battery" under "Pause to save power" and unplug. It changes once you plug in.

**Several monitors**

- [ ] The tray's menu names what each shows, by its place. Next wallpaper, Previous wallpaper and Add to favourites change only that one.
- [ ] "Same on all" has one line in the menu, and "Span all" is a single picture that goes on from one to the next.
- [ ] Choose a picture of your own for one monitor in Windows. At the next change it stays, and a note says so once.

**Night, keys and starting**

- [ ] Under Advanced, turn on Dim at night and choose times round now. After Save the wallpaper is dimmer, and as before after the time.
- [ ] Choose each of the keys under Schedule, save, and press them from another program.
- [ ] On the first start, "Start when I sign in" is ticked at the bottom. Sign out and in: Skifte runs, without a note.
- [ ] With 1.4 running, start this one: it offers to take over, and does.
- [ ] Lock the PC after a first start: the lock screen has the main monitor's pattern, and follows Next and Previous.
- [ ] After an update from 1.4 the lock screen is as it was, whether it was on or off.
- [ ] Choose "Different pattern" for the lock screen. Change the brightness and save: the lock screen has the same pattern with the new brightness.

**Looks and weight**

- [ ] The settings window is sharp and nothing is cut off at your text size.
- [ ] In Task Manager's Details, Skifte has under 3 MB in "Memory (private working set)" and 0 CPU.
- [ ] Turn on "Start when I sign in", sign out and in. The icon is there.

**Remove** (do this last)

- [ ] With two monitors showing different pictures before the first start, each gets its own back.
- [ ] Anything you've chosen in Windows since then stays as it is.
- [ ] In the settings, under Advanced, choose Remove. Your earlier wallpaper and screensaver are back, the icon is
      gone, and it no longer starts at sign-in. Windows asks for approval if the screensaver was on. If you had Windows Spotlight, Skifte says that
      Windows doesn't let programs turn it on, and opens the page where you can.
- [ ] `%LOCALAPPDATA%\Skifte` is gone. One picture stays there only if it's the wallpaper you
      got back and its original file no longer exists.
