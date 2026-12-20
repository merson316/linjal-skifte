# Following Linjal

Skifte's patterns are a port of Linjal's, as they were at the commit in `tests/ref/PIN`. The files in
`tests/fixtures` are that commit's own output, and `make test` compares Skifte with them.

Every Monday `.github/workflows/linjal.yml` makes the same output with the newest Linjal
(`tests/ref/drift.sh`, which also runs by hand). If something differs, it opens an issue, or brings
the open one up to date. Changes to Linjal's editor and website don't show up there.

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
3. Run `make fixtures`, and keep what's needed of the old output for seeds already in use.
4. `make -j4 test` now fails where Skifte is behind. Change `src/core` until it passes.
5. Add new patterns and colours to the settings window, and compare by eye with `tests/look`.
6. Wait for the checks on Windows, then release. Name the Linjal commit in the release notes, and
   close the issue.
