# Following Linjal

Skifte's patterns are a port of Linjal's, as they were at the commit in `tests/ref/PIN`. The files in
`tests/fixtures` are that commit's own output, and `make test` compares Skifte with them.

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
A link that's newer than that, or names a kind, style or other name Skifte doesn't know, is refused
with a message that a newer Skifte will open it, never drawn as a guess.

Version 3 (Linjal's pull request #6) adds Heat map and Dither, and draws the other kinds as version 2
does, so Skifte reads those. Links of the two new kinds are refused as newer until they're ported. A
pattern that moves is opened as it is when still.

`tests/ref/link-cases.txt` holds links of each version. `link-read.mjs` has Linjal read and draw
them, and `make test` has Skifte do the same. Its first line is the newest version Linjal makes, so
when Linjal adds one, the weekly check says so (`link-read`: other output). Then:

1. Read Linjal's new step in `src/editor/patternLink.ts` (`STEPS`).
2. Take it back in `pattern_from`, raise `LINK_VERSION_READ`, and add links of the new version to
   `link-cases.txt`, for every setting the step changes.
3. To check them before the pin moves, run `link-read.mjs` on the newer Linjal and compare it with a
   `build/dump link-read` built with `LINK_VERSION_FOLLOWED` set to the new version.
4. When the pin moves past it, raise `LINK_VERSION_FOLLOWED` and turn the step around: the pattern
   code now draws the new version's settings, and older links are taken up to it.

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
4. `make -j4 test` now fails where Skifte is behind. Change `src/core` until it passes.
5. If a seed gives something else now, raise `SEED_CHANGES` in `src/core/pattern.h`, move the marks
   above it one up, add one for the last release, and have `pattern_of` give its seeds what they gave.
   Wallpapers in use and Previous then stay as they are. Links name Linjal's version (`"v"`) as well.
6. Add new patterns and colours to the settings window, and compare by eye with `tests/look`.
7. Put the new version in `src/win/app.h`. Wait for the checks on Windows, then release. Name the Linjal commit in the release notes, and
   close the issue.
