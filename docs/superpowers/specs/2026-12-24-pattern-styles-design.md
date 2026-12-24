# Patterns by style, and Only these

[owner, 2026-12-24] "I think we need a new pattern selection feature so new users can quickly select "similar" patterns." What makes them similar: "You have pixel art like what we just added, Nu industrial which is completely different, and then your more usual abstract wallpapers that we started with."

The Patterns page groups its tiles as Linjal does, by how they're drawn. So Layers holds waves, tartan, op art and pixel-art lakes, and Select all there gives a mix that nobody has asked for.

## Approaches

- **Regroup the page by style, with Only these on each heading** (picked by the owner: "1 looks good"). One set of groups to learn, and almost nothing added to the program. Abstract is a long section.
- A row of style buttons above today's groups: easiest to spot, but the page would sort the patterns in two ways.
- Ask at the first start: friendliest for new users, but the most work, and it's gone when they change their mind.

## What the user sees

- **Four styles instead of the four groups**, the short ones first, so that a new user sees that there are different styles without scrolling past 24 tiles [call]:
  - Scenes (2): Isometric city, Pixel land.
  - Graphic (4): Op art, Dither, Nu Industrial, Heat map.
  - Fabric and tiles (9): Bricks, Herringbone, Chevrons, Quilt, Plaid, Scales, Arches, Weave, Sashiko.
  - Abstract (24): the rest.
- **Each heading has Only these, Select all and Clear.** Only these ticks the patterns of that style and unticks all others. Nothing is kept until Save, as with every other choice, so closing and answering No to "Save your changes?" takes it back.
- **More than one style:** Only these on the first, then Select all on the next.
- The Colours page stays as it is [call].

## What must not change

- The patterns that are ticked now stay ticked after an update.
- How often each pattern comes up, and what each seed and link gives: `family` and `KIND_ORDER` stay as they are, as the seeds depend on them.
- The size limit of the program.

## How [call]

- `KINDS` gets a `style` beside its `family`; the page goes through the styles and `choose_group` goes by them. Within a style the tiles are in `KIND_ORDER`.
- A pattern added later must be given a style. `docs/following-linjal.md` says so. Botanical would go in Scenes.
- Screen readers are told which style each link is for: "Only Scenes", as with "Select all Scenes".
- Tests: a unit test that each style has the patterns above; in `tests/win/smoke.ps1`, Only these ticks just that style, Select all adds another, and closing without saving keeps what was saved.
- The picture of the settings window in the README is taken again before the next release.
