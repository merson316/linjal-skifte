# Following Linjal

Skifte's patterns are a port of Linjal's, as they were at the commit in `tests/ref/PIN`. The files in
`tests/fixtures` are that commit's own output, and `make test` compares Skifte with them. (Those named `old-*`, `v1-*`, `v13-*`, `v14-*`, `v15-*`, `v16-*`, `v17-*`, `v18-*` and `v20-*` are what earlier versions
gave, whose seeds are still in use.) `tests/look` draws some seeds with both and says how far apart the
pictures are, which is the only check of glow and the like. (Mosaics differ there: Skifte strays its
cells' colours by numbers of its own.)

Every Monday `.github/workflows/linjal.yml` makes the same output with the newest Linjal
(`tests/ref/drift.sh`, which also runs by hand), and with each of Leon's open pull requests that
touches the code Skifte is ported from (`tests/ref/drift.sh pull/<number>`). If something differs, it
opens an issue, or brings the open one up to date. Changes to Linjal's editor and website don't show
up there.

## Link versions

Linjal's links say which version of its patterns they were made for (`"v"`), and Linjal draws each
as that version did, by taking it up one version at a time. Skifte draws as the Linjal in `PIN`
does (`LINK_VERSION_FOLLOWED` in `src/core/link.h`), writes that version in its own links, and
reads links up to `LINK_VERSION_READ`, taking each newer version's change back in `pattern_from`.
Versions 5 to 13 and 15 to 38 only added kinds, marks and settings; 14 has each wave of Ridgelines say its own height,
where older ones shared one out (`ridgelines_from` takes them up).
A link that's newer than that, or names a kind, style or other name Skifte doesn't know, is refused
with a message that a newer Skifte will open it, never drawn as a guess.

Skifte's own Contours keep the names from before version 2: its `V_CONTOUR_MAP` is Linjal's Bands with
contour lines, and its bands with outlines are Linjal's Outlined (`pattern_linjal_variant`). Every
setting that only Heat map, Dither or Nu Industrial has is in the lists in `src/core/own.c`, which throws,
reads and writes them. Sashiko, Ridgelines, Weave, One line, Op art, Isometric city, Pixel land, Guilloche, Engraving, Botanical, Spectrogram, Scanlines, Growth, Split color, Light bars, Glass lights, ASCII, Readouts, Figures, Turing, Circuit board, Coral, Map, Flux, Carved, Black hole, Folded, Wireframe, Marbling, Mid-century, Petals and Metro each have files of their own (`src/core/kinds.h`). Letters in Nu Industrial and Figures are Linjal's outlines: `tools/make_lettering.mjs` writes
`src/core/lettering.c`. ASCII's and Readouts', and Figures' small type, are cut from the font the same way, by `tools/make_ascii_letters.mjs`, and Map's three typefaces from Linjal's own by `tools/make_map_letters.mjs`, which has only the characters that maps write, and in the plain one those of Metro's names: a new word on them may need more. A pattern that moves is opened as it is when still, and margins, borders and finishes (grain, folds, light over the picture) are left out, which it says.

`tests/ref/link-cases.txt` holds links of each version. `link-read.mjs` has Linjal read and draw
them, and `make test` has Skifte do the same. Its first line is the newest version Linjal makes, so
when Linjal adds one, the weekly check says so (`link-read`: other output). Then:

1. Read Linjal's new step in `src/editor/patterns/patternLink.ts` (`STEPS`).
2. Take it back in `pattern_from`, raise `LINK_VERSION_READ`, and add links of the new version to
   `link-cases.txt`, for every setting the step changes.
3. To check them before the pin moves, run `link-read.mjs` on the newer Linjal and compare it with a
   `build/dump link-read` built with `LINK_VERSION_FOLLOWED` set to the new version.
4. When the pin moves past it, raise `LINK_VERSION_FOLLOWED` and turn the step around: the pattern
   code now draws the new version's settings, and older links are taken up to it.

### Exceptions

**Colours of their own.** Most seeds give Nu Industrial, Sashiko, Ridgelines, Weave, One line, Op art, Isometric city, Pixel land, Engraving, Spectrogram and Scanlines colours made for them, and all of them give Botanical and Map their own, as in
Linjal. Skifte uses those only while all colour sets are chosen; otherwise it takes one of the chosen sets. A Spectrogram goes from quiet to loud through its colours, so a chosen set's are put in
order after the ground, those most like it first. Scanlines puts it in the order a screen needs, as Linjal does (`takesColors`). A Botanical wears
it as Linjal's does: its greens on the leaves, its warm colours on the flowers and its palest in them (`botanical_wear`).

**Rays.** In Linjal a twisted ray whose outline comes by the same corner twice is left out or drawn across the
others, and straight rays wider than half a turn leave a hole. Skifte fills both. That's about 1 seed in 400
with a twist, and only larger sizes or links without; all others are the same.

**Links that ask for too much.** Dots or dashes less than a unit apart are drawn as a fainter line, Chevrons have at most
about 20,000 pieces, and Dither with very many glows has softer ones. An Engraving's lines are
never closer than size 4, and one that would take minutes loses its shadows first and then its last lines (`MOST_SHADED` and
`MOST_WORK` in `src/core/engraving_parts.h`): only chains or shells by the dozen, large and under many lights, come to that. Guilloche leaves out the weaves past 250,000 points and
draws curves past 8 million pieces (half as many in a crop, which has them twice) as straight ones, and lines whole that would have more than 4 million dashes, or 600,000 where
their width changes; a ribbon's lines go no further past its ends than its own length; and a link with more than 24 rings, 32
weaves or 1,100 numbers of its own is refused. No seed gives any of these.

**Dashes that a line's end cuts short** are flat in Sashiko, Ridgelines, Weave and One line, as in Linjal, and rounded in the
older ones, which keep the pictures they've had.

**Ridgelines' Waves and rims, and arcs that swell in Truchet,** are only in links: no seed throws them, in Linjal or in Skifte.

**A crop** (a part of the pattern nearer, turned and moved) is only in links too. The finished scene is moved, not its pixels
(`src/core/crop.c`), so it's sharp however near. Dashes or dots that are too fine to draw one by one stay a fainter line in it.
**Botanical's** breeze and growing are moving parts: a link of one part of the way is drawn as it stands there.

**Light bars'** row ids, **Glass lights'** piece ids, **ASCII's** scene ids and **Readouts'** and **Figures'** card ids have to differ: a link that repeats one is refused, though Linjal opens it.

**Readouts** deals at most 100 cards. A dealt card that's under 0.03 of the picture is drawn, though Linjal then makes no picture at all, and
so does an instrument that its card's words leave no room, which Skifte leaves out.
A link whose cards and their echoes cover the picture more than 150 times is refused, and past `MOST_STRETCHED` very thin cards stay empty.

**Figures** shares its cards, frames, inks and pen with Readouts (`src/core/cards.c`, `pen.c`) and the same 100 dealt cards. A link whose figures and
their copies cover the picture more than 75 times is refused, and past `MOST_FIGURE_WORK` drawn places the cards that are left stay empty.

**Turing** can stray a little from Linjal's outlines where two places in a folded picture are as far from a line and rounding decides, so
`tests/compare.py` allows it a few places more or fewer. **Circuit board's**, **Coral's** and **Map's** part and piece ids have to differ as well, and so do those of **Flux's** parts, **Carved's** pillars, **Black hole's** holes,
**Folded's** screens and fillings, **Wireframe's** things and what's done to **Marbling's** ink.

The noise behind Contours, Coral and Map (`src/core/contours.c`) weighs each octave by a power, not by multiplying on, since
the last bit can decide where a branch goes. **Map** writes with the pen of Readouts and Figures. What each of its shores adds up to is rounded, so
`tests/compare.py` compares those within a twentieth.

**What a button throws** in Linjal (one more setting now and then in Randomize and Remix, `extraThrows.ts`) isn't in its seeds, so Skifte has no part of it.

**Carved, Flux, Folded and Wireframe** have limits that only links can come to. A carving has at most 40 steps, and where its edges add up to more than
`MOST_LENGTH` picture heights only every second or third step is cut. Flux's wind is at most 3 times as dense as usual. Folded has at most `MOST_FOLDED` panels,
their copies counted, and `MOST_ACROSS` lines across them. A thing in Wireframe has at most `MOST_LINES` lines each way, and past `MOST_WORK` what's behind
other things is no longer hidden. `tests/test_heaviest.c` asks each for the most there is.

**Marbling** has no outlines: each pixel is taken back through all that was done to the ink, to the drop it came from (`src/core/marbled.c`). Linjal
does that on the graphics card, Skifte on the processor, with the same steps (`src/core/marbling.c`). Linjal looks at each pixel in 4 to 16 places, Skifte only by an edge and
where the pixels beside it differ, and then in 4 or 8, which comes to about one level of 255 on average at most. A sheet with more than `LONG` steps, which only a link has, is looked at in fewer places, and coarser.
`tests/compare.py` compares the steps exactly and the colours within 0.012.

**Mid-century** is one flat picture with every colour cut out of the others, as in Linjal. Skifte finds the colours along 16 lines across each row of pixels
(`src/core/cutout.c`), and the edges only for outlines. Linjal loses a band now and then, in about 1 seed in 100: mostly where half circles cut as if by hand have their flat sides together. Skifte draws them all. `tests/compare.py` compares how much of the picture each colour has and where, within a ten-thousandth.

**Glow** reaches a little further than in a browser.

**Tiles that repeat without a seam** aren't drawn: a link that asks for one is refused.

**Patterns with next to nothing to see** are passed over when a random one is chosen (`src/core/worth.c`), about 1 in 40.
So are mosaics whose colours sweep once round the middle, as the last colour meets the first in a hard line, and
those of very small cells in colours at random, which look like static, and One line's fine straight lines in black
and cream, which flicker, and Glass lights on paper with outlines on, which a line round every fine ring turns grey,
and Carved ones of one colour with hardly a wall in them, and Folded ones that are mostly solid black,
and Marbling whose few drops nearly all fell past the edges.

**Blank corners** are passed over as well: a mosaic or Colour wash with a corner that's all black, or all white without lines there.
So are Light bars burnt out to white, a Map in steps of height that's mostly one flat sea, and a Nu Industrial sheet with next to nothing on it.

**Odd ones** are passed over too (`pattern_is_odd` in `src/core/odd.c`), and **scarce ones** (`pattern_is_scarce`) four times in five: those are
good only now and then, such as a Penrose with a round glow in the very middle. Both were found by marking about 4,000 wallpapers good or bad by hand, and then
by a review of all patterns (see "Reviewing a new pattern"). `odd.c` has a line or a few for each pattern. A rule is for what's bad far more
often than good, and not for one wallpaper. What the reviews taught, for patterns to come:

- Bad: corners all white or black, colours in a spiral or glowing from the very middle (to one side is fine), colours at random that
  hide the shapes, a screen that's mostly empty, few and steep waves, thick dashes on small shapes, and anything torn, sliced or bent until nobody can tell what it is.
- Good: smooth gradients, filled screens, calm order, one clear subject.

How a seed or a link is drawn is the same as ever.

**Splinters** in use from Skifte 1.4 and before keep the picture they had. Linjal shuffled the shards with a sort whose
comparison was random until its pull request 9, so that browsers disagreed; now every one gives the same, and so does
Skifte for new seeds and for links. `sorts_shards` in `src/core/pattern.h` keeps the old order for older seeds.

**A pattern's own colours** (32 patterns have some) come while no colour set is left out, or always with "Always use patterns' own colours" (`its_own`). With that on and no set
chosen, only those patterns are drawn: `KINDS_WITH_OWN` in `src/core/settings.c` has them, and a test checks it.

## Reviewing a new pattern

Every new pattern goes through this before it's released, and so does one that Linjal changed a lot. The tools are in `tests/review`; they need Python with Pillow.

1. `make build/review`, and set `REVIEW` to a new folder on the disk for what's drawn (not in `/tmp`, which is in memory).
2. Look for what's bad, in two rounds: one reviewer studies the pattern's settings and writes rules, another checks each rule with fresh eyes on wallpapers
   nobody has looked at. `study.js` is that as a workflow for Claude Code, with about three patterns to an agent. For one or two patterns the same can be
   done by hand with `lab.py`: `options`, `examples`, `deal`, `sweep`, and `rule` for each rule. Linjal has examples of every pattern, made by hand to
   show it at its best (`examples/patterns`): `examples` has them drawn, and `rule` says which of them a rule would pass over. One that does is a reason to look
   at the rule again, and to ask the user, whose own answers count for more.
3. `report.py RESULT.json` and then `serve.py 0.0.0.0` show the report, by a link with a key in it that it prints: what's good, what's bad, what could be better. The user says where it's right or wrong. Its last
   page has the examples of all patterns that the rules pass over now, without those answered for before. Don't make
   rules of it before that.
4. Write the rules that were agreed to in `src/core/odd.c`, or in `src/core/worth.c` where it has to be drawn to tell. `answers.py` checks them against the answers.
5. Delete the cache, look at fresh ones with `lab.py deal` in several colour sets, and add a test to `tests/test_worth.c`.
6. Stop the server and delete the folder. Keep the answers, in `~/data/linjal-skifte/marks`.

## What to do with a change

| Change | When |
|---|---|
| Links that Skifte makes no longer open as the same picture | Soon |
| New patterns, colours or settings | The next batch, as a feature release |
| A fix to a pattern | The next batch |
| Other pictures from the same seed | The next batch; seeds already in use keep their picture |
| The same output from other code | Nothing, or only move the pin |

Wait until a round of changes in Linjal is finished, and take them together.

## Taking a batch

1. Put the new commit in `tests/ref/PIN` and run `tests/ref/setup.sh`.
2. Mend the scripts in `tests/ref` if they don't run, and have them print any new settings.
3. If a seed gives something else now, first copy what's needed of the old output to files named after
   the last release, as `tests/fixtures/v1-*.txt` are. Then run `make fixtures`.
4. `make -j4 test` now fails where Skifte is behind. Change `src/core` until it passes. `tests/kind.py` says how much of one
   new kind is right (`REF` names another folder of fixtures to compare with).
5. If a seed gives something else now, raise `SEED_CHANGES` in `src/core/pattern.h`, move the marks
   above it one up, add one for the last release, and have `pattern_of` give its seeds what they gave.
   Wallpapers in use and Previous then stay as they are. Links name Linjal's version (`"v"`) as well.
6. New kinds go at the end of `enum Kind`, with a style in `KINDS`: the settings window groups the patterns by it. `settings_more_kinds` turns them on for those who had all of
   the kinds there were (`kinds-known` in settings.ini). There are 64, which is all that a number of 64 bits has room for (`Settings.kinds`): one more needs another way to keep them. Add new patterns and colours to the settings window, and compare by eye with `tests/look`.
7. Review each new pattern for bad wallpapers, as under "Reviewing a new pattern". No release before the user has answered the report.
8. Put the new version in `src/win/app.h` and `src/win/app.manifest`. Wait for the checks on Windows, then release. Name the Linjal commit in the release notes, and
   close the issue.

## Size

The program is to stay as small as it can, and each new pattern adds 30 to 60 KB, or up to 140 KB for one that draws whole scenes. `tests/check_imports.sh` holds the
limit. Before raising it for a new pattern, look for what the pattern has of its own that others have already, store
tables as small whole numbers and not as text or doubles, and format text with whole numbers only (`%f` and `%g` aren't
used, nor is `strtod`: `number_at` reads numbers). `-Wl,-Map=map` shows what each file takes.

A `Pattern` holds the options of every kind, so each new kind makes all of them larger: it's 142 KB. The program asks Windows
for a stack of 8 MB, as Linux gives the tests. Don't keep lists of patterns on it, and hand them on by pointer. The build fails if one function takes more than 500 KB of it.
