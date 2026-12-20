# New settings, more choices, and a better menu

[owner, 2026-12-20] "Think about what customisation options we want … Put in any that make sense from a user perspective (an advanced mode/tab/dropdown is recommended). WinUI design worth it? Maybe a preview … Dark mode? Basically, make it look fancy. Including the right click menu." The owner was asleep while this was made, so every choice below is [call].

The first design still holds: resource usage is key, and the tray process stays as small as it was.

## Approaches

- **WinUI 3.** The real Windows 11 controls, but it needs the Windows App SDK (tens of MB), Microsoft's compiler, and much more memory. Not for a 150 KB program.
- **Plain Windows controls in dark mode.** Small, but Windows has no supported dark mode for them, and there's no picture in it.
- **Plain Windows controls that Skifte paints itself** (picked). They keep the keyboard and screen readers working, look like Windows 11's settings, and cost nothing while the window is closed, as it's a process of its own.

## The window

    +------------------------+---------------------------------------+
    | [ preview, 16:9      ] |  Patterns             Select all Clear |
    | Shards in Deep sea     |  [pic] [pic] [pic] [pic] [pic]        |
    | [Another] [Use this]   |  [pic] [pic] [pic] [pic] [pic]        |
    |  Patterns              |  [pic] [pic] [pic] [pic] [pic]        |
    |  Colours               |                                       |
    |  Schedule              |                                       |
    |  Screensaver           |                                       |
    |  Advanced              |                      [Save] [Cancel]  |
    +------------------------+---------------------------------------+

- The preview shows a pattern as the choices now stand, and changes with each of them. "Another" shows the next; "Use this" saves and puts it on the desktop.
- Light or dark as Windows is, with its accent colour. In a high contrast theme, that theme's colours.
- The preview has the shape and layout of the main monitor. "Use this" puts that one pattern on every monitor; after that each gets its own again, if that's chosen.
- Nothing is changed before Save (or "Use this"). On the first run, what was previewed is the first wallpaper.

- [owner, 2026-12-20] "a note about Linjal, with a link to the repo": at the bottom left on every page.

## The choices

| Page | Choice | Usual |
|---|---|---|
| Patterns | each of the 29 | all |
| Colours | each of the 17 sets; made-up colours; four colours of your own; shades of Windows' accent colour | sets only |
| Schedule | change every; a different pattern on each monitor; wait while on battery; start at sign-in | 1 hour; yes; no; no |
| Screensaver | use it; change every; fade: none, 1 second, 3 seconds; Windows' wait time | no; 30 s; 1 s |
| Advanced | pattern size 50-200 %; brightness 40-100 %; colour strength 0-150 %; Defaults; Remove | 100 % |

Left out, as few would miss them: hotkeys, different choices for each monitor, times of day, own pictures.

## The menu

    Next change in 23 minutes
    -------------------------
    Next wallpaper
    Previous wallpaper
    Save this picture
    Copy a link to it
    -------------------------
    Change every            >
    Pause
    Settings...
    -------------------------
    Quit

- Windows' own menu, dark when Windows is, with icons.
- Previous goes back up to nine. Earlier patterns are drawn with the choices as they are now, so one that's no longer wanted comes back as another. Save draws the picture again in 8K into `Pictures\Skifte` and shows it there.
- [owner, 2026-12-20] "save the current wallpaper, both in a high quality image and another as a share link through linjal". The link is the kind that Linjal's Patterns page makes, with the pattern in the link itself. [call] Not the uploaded kind that Linjal added the same night: those expire after 30 days at most, hold a whole drawing, and would need Skifte to go online.

## Linjal's new patterns

[owner, 2026-12-20] Linjal added 14 patterns, variants of some it had, and new colour sets; Skifte has them all, from its commit 36bd715.

- Seeds now give what that version gives. A seed from the first version of Skifte still draws the picture it drew: the old generator is kept for it, and files mark the new seeds (by adding 2^32).
- The old choices carry over. All 15 patterns become all 29, and all 12 sets all 17; otherwise only those chosen stay. Woodland, which Linjal dropped, is drawn only for old seeds.
- Links open on Linjal's page as it is now. It deals mixed and shaded colours to a mesh's cells in another order than before, so for an old mesh picture the link can show the same shapes and colours with the colours in other places.

## When it changes

[owner, 2026-12-20] "It should match the clock." Every 15 minutes is at :00, :15, :30 and :45; every 4 or 12 hours counts from midnight, and every day is at midnight, all in local time. A change asked for from the menu doesn't move the next one. One that was missed (asleep, locked, a game) comes as soon as it can, and the next is on the clock again.

## Limits

- Tray under 3 MB private and no CPU while idle, as before. Program under 500 KB.
- With the usual choices a seed still gives exactly Linjal's pattern.
