# Changelog

pstretch follows [semantic versioning](https://semver.org). Until 1.0.0, a minor version may change parameters, so presets saved with an earlier version can restore differently.

The version is set in `CMakeLists.txt` (`project(PSTRETCH VERSION ...)`) and shown at the top right of the screen.

## [0.2.0] - 2026-11-29

- In 14-21 `CV 1` to `CV 8`: generic jacks that any control can be mapped to in the general panel, appended so that presets keep their jacks.

- In 12 `A Position` and In 13 `B Position` add to each deck's Position in file mode, with an orange mark; appended after A/B so that presets keep their jacks. A Position change now settles when it stays within a step for 60 ms; it had to stay exactly equal, which a CV never does.

- Stretch, Pitch, Mix and A/B show an orange mark where their CV moves them, and the moved value; Stretch, Diffuse and Tone also show the modulation while it targets them. See [Using](../../docs/USING.md#buttons).

## [0.1.1] - 2026-10-08

The mix page (A/B, Route, Window) could not be reached: the editor stacked every page as a row, and the screen holds six. It now scrolls. A long Up or Down jumps between decks, a long Right to the mix page and a long Left back.

## [0.1.0] - 2026-10-08

First release, as the module `strc`. Two PaulStretch decks, each stretching its input, a capture of it, or a clip streamed from a folder. Per deck: stretch, diffusion, pitch, tone and mix; freeze and grab; an LFO or envelope follower on diffusion, stretch or tone, with LFO and gate outputs. A window of 4096 to 32768 samples. See [README.md](README.md).

Two changes to the sk-engines voice:

- A grain reads `window * pitch` input samples. sk-engines bounded the live read head and the file read-ahead by one window. Pitched up, a grain then read past the newest input into audio about 5 seconds old.

- Capture now records into a second ring while it loops the first. sk-engines stopped recording on capture, so Grab and the gate only restarted the old loop.
