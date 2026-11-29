# Changelog

glitch follows [semantic versioning](https://semver.org). Until 1.0.0, a minor version may change parameters, so presets saved with an earlier version can restore differently.

The version is set in `CMakeLists.txt` (`project(GLITCH VERSION ...)`) and shown at the top right of the screen.

## [0.2.0] - 2026-11-29

- In 12-19 `CV 1` to `CV 8`: generic jacks that any control can be mapped to in the general panel, appended so that presets keep their jacks.

- Five inputs, appended after B P2 so that presets keep their jacks: In 7 `A/B` adds to the crossfade, In 8-9 `A Level`, `B Level` add to each deck's Level (each with an orange mark), and In 10-11 `A Regen`, `B Regen` are triggers that act as Regen.

- P1, P2 and Pitch show an orange mark where their CV moves them, and the moved value. See [Using](../../docs/USING.md#buttons).

- Button 5 no longer shows Load: the module loads no files, and the browser it opened did nothing.

## [0.1.1] - 2026-10-08

A long Up or Down jumps between decks, a long Right (Prog +) to the mix page and a long Left back.

## [0.1.0] - 2026-10-08

First release, as the module `gltc`. Two decks, each running one of 12 Noisferatu algorithms, with two algorithm parameters, pitch, tone and level, and CV for pitch (V/oct) and both parameters. A/B crossfade, three stereo routes, and an output per deck. GPLv3. See [README.md](README.md).
