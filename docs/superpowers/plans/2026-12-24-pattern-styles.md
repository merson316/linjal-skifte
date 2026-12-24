# Patterns by style: plan

**Goal:** the Patterns page groups its tiles by style, with Only these on each heading.

**Spec:** `docs/superpowers/specs/2026-12-24-pattern-styles-design.md`

**Constraints:** `family` and `KIND_ORDER` don't change; the ticked patterns stay as they are after an update; the program stays under 930,000 bytes.

## Task 1: the styles (`src/core/pattern.h`, `src/core/pattern.c`, `tests/test_engine.c`)

- [ ] Test `every_pattern_has_a_style`: `kinds_of_style` gives exactly the patterns in the spec for Scenes, Graphic and Fabric and tiles, 24 for Abstract, and together each pattern once.
- [ ] `enum Style { STYLE_SCENES, STYLE_GRAPHIC, STYLE_FABRIC, STYLE_ABSTRACT, STYLE_COUNT }`; `enum Style style` right after `family` in `KindInfo`, so that a pattern without one doesn't compile; `uint64_t kinds_of_style(enum Style style)`, a bit for each kind.
- [ ] `make build/test_engine && build/test_engine`; `tests/fixtures` unchanged and `make test` passes, as no seed gives another picture.

## Task 2: the page (`src/win/dialog.c`, `src/win/app.h`, `tests/win/smoke.ps1`, `docs/following-linjal.md`)

- [ ] `tests/win/smoke.ps1`: Only Scenes then Select all Graphic, saved, leaves `kinds=` those six; Only Abstract then Close and No leaves it so; all four Select all, saved, give all 39.
- [ ] `IDC_GROUP_ONLY 720`; the headings go by `STYLE_COUNT` and are named Scenes, Graphic, Fabric and tiles, Abstract; the link is "Only these", and "Only Scenes" and so on to screen readers. The Colours page doesn't have it.
- [ ] `docs/following-linjal.md` step 6: give a new kind a style.
- [ ] Build, check the size, look at the page on Windows at 100 and 200 percent, commit, push.

## Review focus

- Only these on the last heading, after scrolling: the tiles above are unticked and painted so.
- A pattern still marked New keeps its mark.
- Only these when that style is already all that's ticked: nothing to save.
- The long heading Fabric and tiles leaves room for three links, also with large text.
