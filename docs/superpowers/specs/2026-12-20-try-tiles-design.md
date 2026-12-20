# Click to try, tick to choose

[owner, 2026-12-20] "Often a double click can be missed and now something is enabled or disabled. As a user I want to test patterns to see if I want to enable something or not." The owner approved a clickable mockup ("This looks good, build it"), with "Another like this" named **Another** and the old "Another" named **Random**. They also asked to organise the pages "ready for expansion, along with giving a good enough size so you can see the pattern examples".

## Approaches

- **Click to try, tick to choose** (picked by the owner). A tile's body only previews; the round tick in its corner is the only thing that turns it on or off.
- A separate "try" mode or a designer with sliders: more to learn, and it can come later on top of this.
- Keep double-click, with an undo: still turns things on by accident.

## What the user sees

- **Patterns page.** Grouped as Linjal groups them: Mosaics (14), Layers (8), Scattered shapes (4), Lines (3), each with a heading, a count, and its own Select all and Clear. 4 tiles a row, each about 110 x 96 with a 104 x 72 picture (twice the old area). The page scrolls between its title and the Save bar; the rail stays put.
- **Colours page.** Two groups: Linjal's sets (17), and Yours (Made-up colours, Your colours, Accent colour), with the four colour buttons on a card under Yours. Same scrolling and tile width.
- **A tile.** Click (or Space) previews it with the rest of what the preview shows: a pattern keeps the preview's colours, colours keep its pattern. A pattern or colours that are off can be tried too. The tile in the preview has a ring in the text colour; ticked ones are bright with the accent ring, unticked ones faded.
- **The tick.** Its own button in the tile's top-right corner (30 x 30, the round mark 20 x 20). It's a checkbox to screen readers ("Use Penrose"). Tab goes to the tile, then its tick.
- **Made-up colours.** Each click makes up new ones. Changing one of the user's colours shows Your colours in the preview at once.
- **Under the preview.** Another (a new take on the preview's pattern and colours, chosen or not) and Random (anything that's on, unlike the last few), then "Use this as my wallpaper" on its own line.
- **New.** A pattern that came in an update has a "New" mark until it's tried once. What's been seen is kept in state.ini; on the first start of this version all of today's count as seen.
- **No double-clicks** on the Patterns and Colours pages. The gallery keeps its double-click, as it turns nothing on or off.

## How [call]

- The preview's seed is always kept exact (or a link), so turning things on or off never changes what it shows.
- A new core function, `settings_try`, gives a pattern of a kind and colours whether they are chosen or not.
- The scrolling part is a child window of its own that clips the tiles, with a thin scroll bar painted like Windows 11's; the wheel, dragging, clicking the bar and moving the focus all scroll it.
- The tile has a window region without its corner, and the tick paints that corner, so neither covers the other.
- Tile pictures are drawn by the same thread as before; at 96 dpi they're about 0.9 MB more, only while the window is open.
