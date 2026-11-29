# Changelog

bard follows [semantic versioning](https://semver.org). Until 1.0.0, a minor version may change parameters, so presets saved with an earlier version can restore differently.

The version is set in `CMakeLists.txt` (`project(BARD VERSION ...)`) and shown at the top right of the screen.

## [0.2.0] - 2026-11-29

- In 16-23 `CV 1` to `CV 8`: generic jacks that any control can be mapped to in the general panel, appended so that presets keep their jacks.

- Six inputs, appended after A/B so that presets keep their jacks: In 10-11 `A Rate`, `B Rate`, V/oct on each deck's speed within Rate's 0.5x to 2.5x (with a mark on Rate); In 12-13 `A Play`, `B Play` and In 14-15 `A Back`, `B Back`, triggers that act as the buttons.

- Book, Mark, Volume and A/B show an orange mark where their CV moves them, and the moved value. See [Using](../../docs/USING.md#buttons).

## [0.1.1] - 2026-10-24

- A book whose `<shelf>/<name>` key ran past 255 characters added a resume entry on every save, until the table's 64 slots held only that book. The key is stored truncated and now matches truncated.

## [0.1.0] - 2026-10-08

First release, as the module `bard`. Two spoken-word decks over a library of shelves of `.wav` and `.raw` books, streamed from the card. Bookmarks from a text sidecar, or placed automatically; read, recite and wander sequencing; positions resumed across sessions. Per deck: rate with pitch keep, voice colour, room, seam fade, and ducking of the other deck. CV for book, mark, volume and next; envelope and bookmark-gate outputs. See [README.md](README.md).
