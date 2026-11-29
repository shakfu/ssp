# Changelog

chorus follows [semantic versioning](https://semver.org). Until 1.0.0, a minor version may change parameters, so presets saved with an earlier version can restore differently.

The version is set in `CMakeLists.txt` (`project(CHORUS VERSION ...)`) and shown at the top right of the screen.

## [0.1.1] - 2026-11-29

- Every control shows an orange mark where its CV moves it, and the moved value. See [Using](../../docs/USING.md#buttons).

- Button 5 no longer shows Load: the module loads no files, and the browser it opened did nothing.

## [0.1.0] - 2026-10-08

First release, as the module `chrs`: sk-engines' Faust chorus, with a CV input per control. See [README.md](README.md).
