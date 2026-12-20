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

## The choices

| Page | Choice | Usual |
|---|---|---|
| Patterns | each of the 15 | all |
| Colours | each of the 12 sets; made-up colours; four colours of your own | sets only |
| Schedule | change every; a different pattern on each monitor; wait while on battery; start at sign-in | 1 hour; yes; no; no |
| Screensaver | use it; change every; fade: none, 1 second, 3 seconds; Windows' wait time | no; 30 s; 1 s |
| Advanced | pattern size 50-200 %; brightness 40-100 %; colour strength 0-150 %; usual values; Remove | 100 % |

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

## Limits

- Tray under 3 MB private and no CPU while idle, as before. Program under 500 KB.
- With the usual choices a seed still gives exactly Linjal's pattern.
