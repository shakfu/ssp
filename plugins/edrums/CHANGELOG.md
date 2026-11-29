# Changelog

edrums follows [semantic versioning](https://semver.org). Until 1.0.0, a minor version may change parameters, so presets saved with an earlier version can restore differently.

The version is set in `CMakeLists.txt` (`project(EDRUMS VERSION ...)`) and shown at the top right of the screen.

## [0.3.0] - 2026-11-29

- In 7-14 `CV 1` to `CV 8`: generic jacks that any control can be mapped to in the general panel, appended so that presets keep their jacks.

- In 3-6 `Trig 1` to `Trig 4` fire each track's drum on a rising edge, as buttons 1 to 4 do; appended after Reset so that presets keep their jacks.

- Button 5 no longer shows Load: the module loads no files, and the browser it opened did nothing.

## [0.2.1] - 2026-10-24

- The step rows start 60 px closer to the track names. With 16 steps they ended at x=1574, under Synthor's menu letters at the right edge; they now end at x=1514.

## [0.2.0] - 2026-10-08

Each track has a trigger output, a Voice switch to send only the trigger, and a Swing of 50% to 75% on its own steps. Rate replaces Div: `/8` to `/2` divides the clock as Div did, and `x2` to `x8` multiplies it over the measured clock period. A 0.1.0 preset restores every track at `x1`.

The pages after the sixth could not be reached: the editor stacked every page as a row, and the screen holds six. It now scrolls. A long Up or Down jumps between tracks, a long Right to the global pages and a long Left back.

## [0.1.0] - 2026-10-08

First release, as the module `edrm`. Four Euclidean tracks, each with hits, steps, rotation and clock division, driving a synthesized kick, snare, clap, hat or tom. Per track: pitch, decay, level, chance, mute, and four timbre controls. A clock and a reset input, a button per track, three stereo routes and an output per track. See [README.md](README.md).
