# Shared-code review, 2026-11-28

Review of code shared across the 20 plugins in `plugins/`. Scope: duplication across plugins, plugin code that reimplements `plugins/common`, and leaky or unused shared code. No new plugins are planned, so extraction is justified only by duplication or bug risk that exists now.

Method: three read-only review passes plus direct reading.

- script plugins: alda, chuck, csound, faust, mlsp, prdt, sapf, scsynth
- audio plugins: bard, breaks, chorus, dexed, edrums, fsyn, glitch, pstretch, radio
- sfct, rack, teletype, gseq, and `plugins/common/ssp`

Line numbers are as of commit c5c7899. Items marked (inference) were not verified by running code.

## Shared-code use

| Source list | Plugins |
|-|-|
| `COMMON_SRC` | all 20 |
| `ENGINE_SRC` | all except rack, sfct, teletype |
| `SCRIPT_SRC` (ScriptProcessor, code editor, keys) | alda, chuck, csound, faust, mlsp, prdt, sapf, scsynth |
| `STREAM_SRC` (Station) | radio, pstretch, bard |
| `FAUST_SRC` | chorus, `examples/tremolo` |
| `CLOCK_SRC` | alda, gseq, mlsp |
| `LAUNCHPAD_SRC`, `MONOME_SRC` | gseq; teletype uses monome and `KEYS_SRC` |

Per-plugin editors are already thin: 35-96 lines, except gseq, sfct and teletype.

## Diverged copies

These are duplicates where one copy has behaviour the other lacks.

1. **`SSPApi.cpp`, 21 copies.** They differ only in colour and categories. breaks, dexed and fsyn lacked the `JUCE_DEBUG` `ScopedJuceInitialiser_GUI`. Done 2026-11-28: `SSP_PLUGIN_EXPORTS(colour, categories...)` in `plugins/common/SSPApi.h`.
2. **Script MIDI input.** Five plugins override `midiNoteInput` or `midiMessageInput` and cast to their engine: chuck, csound, faust, prdt, scsynth. csound sends its engine notes only, rebuilt as 0x90/0x80, though `CsoundEngine::midi(status, d1, d2)` accepts any channel message. prdt forwards full channel messages. The "MIDI notes: N" status line is written 5 times.
   Done 2026-11-28: `ScriptEngine::midi()` and `midiNote()`, fed by `ScriptProcessor::midiMessageInput`. csound keeps each message's channel, so channel n starts `instr n` (user's choice over mapping all to channel 1). It writes program change and channel pressure as two bytes. The status line is still written per plugin.
3. **`@clock` parsing in alda and mlsp.** alda `clockLine` (`AldaEngine.cpp:60-87`) rejects bad sources and out-of-range ppqn. mlsp `options` (`UseqEngine.cpp:122-149`) uses `atoi` and clamps: `@clock fast` becomes INPUT at 1 ppqn, `@clock 200` becomes 96. alda redefines `Clock::Source` as its own enum and keeps it equal with static_asserts.
   Done 2026-11-28: `Clock::parse` in `Clock.cpp`; mlsp's `options()` fails compile on a bad line; alda aliases `Clock::Source`.
4. **Gate thresholds.**
   - radio reset: `cv > 0.5f` (2.5 V), no hysteresis (`RadioEngine.cpp:201`).
   - sfct cut: 2.5 V, no hysteresis (`sfct/Source/PluginProcessor.cpp:533`).
   - pstretch, bard, edrums: Schmitt trigger, 2 V on, 1 V off.
   - breaks: 1 V on, 0.25 V off.
   - teletype, alda, mlsp redefine `CV_PER_VOLT` (0.2) and trigger constants already in `Engine.h` and `Clock.h`.
   Done 2026-11-28: `Schmitt` in `Dsp.h` for radio, pstretch, bard, edrums and sfct's cut. breaks keeps its thresholds; sfct's Rec gate is a level, unchanged. The redefined constants remain.
5. **Load soft key.** `EngineEditor` always adds Load and the file browser. glitch, edrums and chorus pass an empty browse dir, so Load does nothing.
   Done 2026-11-28: `browseDir` is `std::optional`; `{}` shows no Load.
6. **Minor drift.**
   - edrums Stereo route sums voices at unity; Random uses a linear pan, about 6 dB lower (`EdrumsEngine.cpp:187-200`). The 2-deck engines use 0.707 and equal-power pans.
   - dexed calls `setValueNotifyingHost` without begin/end gestures; radio and breaks use them.
   - Key hints: sapf omits C-R and C-S-S; mlsp omits C-L and C-S-S. All four keys work.
   - MIDI Stop: alda releases notes, gseq stops all notes, mlsp ignores it. `Clock.h:43` and `mlsp/README.md:103` disagree on the intended behaviour.
   - (inference) mlsp calls `resetInput` only while its reset flag is on (`UseqEngine.cpp:297`). A reset input already high when the flag turns on may fire once.

## Dead and single-user shared code

Dead, verified by grep over `plugins/`, tests, CMake and docs:

- `.cpp` in `COMMON_SRC`: `MultiViewEditor`, `MultiBarEditor`, `TableParamEditor`, `LineMiniEditor`, `MiniParamView`.
- Unreferenced headers: `controls/WaveDisp.h`, `LineScope.h`, `XYScope.h`.
- Unused classes: `SimpleValueControl`, `LineValueControl`, `BarValueControl` (`ValueControl.h`); `LineParamControl` (`ParamControl.h`); `BaseIntParameter` (`BaseParameter.h`).
- `EngineProcessor::sampleRate()`: no callers.

Done 2026-11-28, all of the above: about 2,100 lines. The static archive already dropped them at link, so binaries do not change. Each plugin compiles 5 fewer files.

Single-user code compiled into all 20:

- `editors/TextEdit.cpp`: used by sfct only.
- `FileSelector`, `TextControl`, `ListControl.h`, `MultiView.h`, `MiniBasicView`: used by rack only.

Leave these; moving them saves build time only.

Single-user hooks in ScriptEngine and ScriptProcessor (1-4 lines each). Leave.

- sapf: `output`, `words`, `wordType`, `pages`.
- chuck: `parts`, `dropPart`.
- scsynth: `readProgram`; `builtin` returning "".
- faust: `maxBlock`, `lastWins`.

## Extraction candidates

| # | What | Instances | Saves | Recommendation |
|-|-|-|-|-|
| 1 (done) | Test harness: `CHECK`/`NEAR`, `Rig<E>`, `threadCount`, `runExample`, `writeWav`; Python build helpers that list `ScriptEngine.cpp` by hand | 16 test suites | ~370 | extract `common/tests` header; adds a `ScriptEngine` test for `parseSpecs` and CV |
| 2 (done) | 2-deck mixer: crossfade law, random pan, limit | radio, pstretch, bard, glitch | ~55 | extract to `Dsp.h`; caller passes crossfade |
| 3 (done; no `on`) | Parameter helpers `value`, `whole`, `on`, `setParam` with gestures | 8 plugins, plus inline copies in 4 editors | ~40 | extract to `BaseParameter.h`; fixes dexed gestures |
| 4 (done) | Stream handoff (`next`/`retired` atomics) | radio, pstretch, bard | ~25 | `Handoff<T>` in `Stream.h`; radio gates adoption on its fade |
| 5 | Library root (`root_`, `lock_`, `rootChanged_`) and selector `quantise` | radio, pstretch, bard | ~30 | small struct in `Station.h` |
| 6 (done) | `declared()`: faust and scsynth keep shadow specs; alda and sapf must call `declare()` and override `declared()` | 5 engines | ~10 | `declare()` sets a flag that skips `declared()`; removes a silent-reset trap |
| 7 | `getName()` override | 8 script plugins | 8 | move into `ScriptProcessor.h` |
| 8 | MIDI-out port and queue | alda, gseq | ~40 | leave; identical, 2 copies |
| 9 | MIDI-in queue and "MIDI dropped" | dexed, fsyn | ~40 | leave unless touched |
| 10 | `ReloadGate` take/publish/silence | csound, faust, prdt, chuck | ~20 | leave |
| 11 | Per-plugin CMake boilerplate | 20 | ~400 | optional `ssp_add_plugin()`; prevents drift only |

## Not recommended

- Moving sfct, rack or teletype onto `EngineProcessor`. `EngineProcessor` copies inputs, splits blocks, runs an idle worker and measures load. I/O, MIDI and state are in `BaseProcessor`, which all three already use.
  - rack hosts other plugins and keeps the trax preset format.
  - teletype runs its own firmware thread.
  - sfct splits its own blocks and needs a post-engine hook that `EngineProcessor` lacks. Saving: about 15 lines.
- A 2-deck engine base class: radio, pstretch and bard differ on purpose in selection, settling and handoff. Items 2, 4 and 5 remove the identical parts without one.
- Merging sfct `ClockTempo` with `Clock`: sfct averages 4 beats with hysteresis because the value sets loop lengths.
- A virtual idle hook replacing `BreaksEngine::onIdle`: the derived destructor would still have to stop the worker.

## Other observations

- The two Faust paths scale CV differently. chorus and tremolo: 1.0 (5 V) spans the range. fstr: a tenth of the range per volt, or 1 V/oct on log controls.
- Copy artefacts in tests: `test_csound.py:69` `"csound" == "csound"` (always true), `test_chuck.py:70` `"chuck" == "csound"` (always false).
- pstretch's status recomputes `pow(64, x)` from the knob, ignoring CV (`PluginEditor.cpp:51`).

## Second batch, 2026-11-28

- Test harness: `common/tests/Check.h` and `EngineTest.h` (`Buffers<IN, OUT>`, `threadCount`, `rms`, `writeWav`). Each `Rig` keeps its own run and capture code. `runExample` and the Python builders stay per plugin; the builders differ in flags, libraries and arguments.
- `DeckMix` keeps the random-pan seed and draw order, so Random pans match the old ones. radio keeps its own generator for the static noise.
- Not done: item 5 (library root, `quantise`), 7 (`getName`), 8-11.

## CV audit, 2026-11-28

Every plugin's parameters against its input jacks. "Missing" means a continuous or performance control with no input, most of all where a sibling on the same deck or track has one. Setup controls (bank, file, route, window, modes, MIDI) are left out.

How a jack reaches a control:

- Fixed in code: `rdio`, `strc`, `bard`, `gltc`, `edrm`, `brks`, `dexd`, `fsyn`, `gseq`, `sfct`; `chrs` gets one per Faust control when built.
- Assignable in the program: `csnd`, `chuk`, `prdt`, `mlsp` (`@pN ... cv N`), `fstr` (`[cv:N]`), `scsy` (a `.txt` sidecar only). Inputs are In 1-8, shared with audio.
- None: `alda` and `sapf` fix their controls without `cv`; `sapf` reads inputs with `adc`.
- `ttyp` (scripts) and `rack` (matrix) route inputs themselves.

Added as fixed jacks, appended after each plugin's inputs:

| Plugin | Jacks |
|-|-|
| `rdio` | In 9 A/B, In 10-11 A/B Level |
| `bard` | In 10-11 A/B Rate (V/oct), In 12-13 A/B Play, In 14-15 A/B Back |
| `strc` | In 12-13 A/B Position |
| `gltc` | In 7 A/B, In 8-9 A/B Level, In 10-11 A/B Regen |
| `edrm` | In 3-6 Trig 1-4 |
| `dexd` | In 3 Resonance CV |

Left for an assignable CV mapping:

| Plugin | No CV on | Inputs used |
|-|-|-|
| `edrm` | per drum: Pitch, Decay, Level, Chance, Hits, Rotate, Drive, Sweep, Tone, Bright, Mute | 6 |
| `sfct` | Level, Pan, Pre Lvl, LPF, FB Amt, loop length (Pos moves the whole window) | 18 |
| `alda` | Transpose, Tempo, Swing, Mute 1-4 (In 3-8 unused) | 2 of 8 |
| `bard` | Keep, Position, Colour, Room, Duck | 15 |
| `strc` | Diffuse, Tone (the internal modulation reaches them), Mod Rate, Mod Depth | 13 |
| `gltc` | Tone | 11 |
| `rdio` | Static | 11 |
| `gseq` | Swing | 2 |
| `dexd` | Level, Feedback, operator levels (integer voice data: coarse) | 3 |
| `fsyn` | Reverb, Chorus | 1 |
| `rack` | track Level and Mute (state, not parameters) | 8 |

Done 2026-11-28 for the table above: CV mappings in the general panel ([USING.md](../USING.md#cv-mappings)), with generic jacks `CV 1` to `CV 8` on the ten fixed-jack modules (`sfct` `CV 1` to `CV 6`). Not covered: switches and lists (`edrm` Mute, choice controls), which a mapping refuses; `rack`'s track levels and `ttyp`, which add no jacks; `rack` passes its 8 inputs to its modules through the matrix.

As on the hardware, by design: `brks` Random and Filter, `ttyp` PARAM, `sapf` Mouse X/Y. `dexd` and `fsyn` play from MIDI only, with no pitch or gate input.

Constraints: new inputs append, never reorder, so saved presets keep their connections. sfct has 6 inputs free; the script engines have none past In 8.

Other findings: sfct's T4 jacks do nothing in norns mode, which its jack table does not say. `docs/script-editor.md` leaves prdt and mlsp out of its lists of engines with `@pN` CV. `CsoundEngine.h:16` says p1..p8; all 16 take CV.
