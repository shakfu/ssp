# TODO

This section exclusively covers common code and issues. Each plugin should have its own TODO.md

## Critical

## High

- [ ] Device-test the MIDI CC automap and mapping fixes (`BaseProcessor`, deployed 2026-11-30). See [docs/USING.md](docs/USING.md#midi-mappings) and [docs/cc-map.md](docs/cc-map.md). Set MIDI IN on the general panel first. Drive it with `make midisend`. Steps 1, 3-6 pass on SSP (2026-12-10, `chuk` with `examples/sequencer.ck`).
  1. `chuk`: CC 14-16 move P1-P3. CC 1, 7 and 64 move nothing.
  2. `rdio`: CC 14 moves A Station, CC 28 moves A/B.
  3. `chuk`: Learn CC 15 onto P1. CC 15 moves only P1; CC 14 then moves nothing.
  4. Learn a note onto a control. Velocity sets it; note off sets it to 0.
  5. Learn channel pressure onto a control. Pressure drives it.
  6. Module on omni: a mapping learned on channel 1 ignores channel 2.
  7. `dexd`, `fsyn`: CC 14 moves the first control (`dexd` Voice). Mod wheel and sustain still work.
  8. `csnd`, `prdt`: CC 14 reaches the program only, not P1.
  9. Two modules on one MIDI IN: on one channel both move; on separate channels each moves alone.
  10. Learn a CC while a keyboard sends aftertouch. Note which message gets mapped: the first to arrive wins.
  11. `sfct`: CC 106 turns track 3 on; CC 110 moves its Rate, and its R voice follows while linked. CC 17 cuts track 1.

## Medium

- [ ] CC automap order (`autoCcOrder()`) for `edrm` (index order reaches voices 1-2 and half of 3: 44 of 69) and `rdio` (CC 30, 31, 102, 103 go to setup switches). `sfct` has one since 2026-11-30.
- [ ] CC automap sends no MIDI OUT echo, unlike learned mappings. Add it only for controllers with motor faders or LED rings.

## Low
