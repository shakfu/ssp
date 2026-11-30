# Changelog

sfct follows [semantic versioning](https://semver.org). Until 1.0.0, a minor version may change parameters, so presets saved with an earlier version can restore differently.

The version is set in `CMakeLists.txt` (`project(SFCT VERSION ...)`) and shown at the top right of the screen.

## [Unreleased]

- Default MIDI CCs reach all four tracks: 11 controls of each track's L voice. In parameter order, the 44 CCs reached only track 1, half of them on setup controls and on its R voice, which a link copies anyway.

## [0.3.0] - 2026-11-29

- Start and End step 0.1 s, or 1 ms while the encoder is pressed; they stepped 1 s, or 10 ms.

- Rate shows an orange mark where a patched T Rate jack moves it, and Start and End where a patched T Pos jack moves them. They had none: the track's CV applies after the controls are read.

- In 19-24 `CV 1` to `CV 6`: generic jacks that any control can be mapped to in the general panel. On a linked track, the follower copies the leader's mapped control.

- The Cut inputs fire above 2 V and must fall below 1 V before they fire again, as the other modules' trigger inputs do. They fired at each rise past 2.5 V, so a noisy gate could cut twice.

## [0.2.0] - 2026-10-24

- `norns` mode has three tracks, six voices, as norns softcut has. Track 4 keeps its settings, is silent, and is skipped by TRK+; `4 loop` keeps four. A preset that plays track 4 in `norns` mode loses it.

- A mono file loaded on a linked track fills its L and R buffers. It filled only the current voice's, and no action copied it to the other side. An unlinked voice still loads into its own buffer, as Save and Clear treat it.

- Holding EN- or EN+ moves to the previous or next voice, at the same page, through every track's L and R voices. It switched between the two sides of one track.

- A preset naming channel 2 or above of a file with more than two channels crashed: the check used the file's channel count, but only the first two channels are read. The load now fails and the preset keeps its file name.

## [0.1.0] - 2026-10-01

First release. Eight mono softcut voices in four stereo tracks, over two shared buffers (`norns` mode) or a pair per track (`4 loop` mode). Per voice: rate, loop, record and overdub levels, crossfade shapes, and input and output state-variable filters with all of softcut's settings. Linked L/R voices stay sample-locked. Per track: input routing (stereo, L, R or L+R), CV for rate, position, record gate and cut, feedback from any track, loop length synced to MIDI clock, and a phase trigger output. Load and save WAV files; clear a loop region, or everything; record a single pass. See [README.md](README.md).

softcut-lib is patched to fix upstream's polarity-inverted recording, and to skip per-sample work with byte-identical output (21% less time per block on x86).
