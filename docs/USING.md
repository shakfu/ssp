# Using the modules

What every module in this repo shares on the SSP. Each module's README covers only its own controls.

## Installing

1. Download `shakfu-ssp-plugins-<VERSION>.zip` from the [releases](https://github.com/shakfu/ssp/releases).
2. Copy the contents of its `BOOT/` folder onto the SD card's BOOT partition. `BOOT/plugins` holds the modules; other folders hold the files some modules read, such as `BOOT/csound` and `BOOT/sapf`.
3. Restart the SSP. Synthor lists the new modules under their 4-letter names (`gseq`, `sfct`, ...).

A module's README names any other files it needs. From a source build, `make install MOD=<name>` copies one module to a mounted card, and the `make install-*` targets copy the extra files ([BUILDING.md](BUILDING.md)).

## Card paths

The card's BOOT partition is `/media/BOOT` on the SSP, and `/media/$USER/BOOT` when the card is mounted on Linux. The READMEs write a path on it as `BOOT/<folder>`.

## A module runs only while a jack is patched

Synthor processes a module only while at least one of its jacks is patched. An unpatched module makes no sound, keeps no time and sends no MIDI. A virtual patch is enough: for a module that only sends MIDI, patch `INPT` IN1 to its first input.

## Buttons

The screen labels the arrow buttons: Up and Down `EN-` and `EN+`, Left and Right `PG-` and `PG+`. Some modules relabel them for their own use, such as `TRK-`/`TRK+` in `sfct` and `ROW-`/`ROW+`/`STP-`/`STP+` in `gseq`.

| Button | Does |
|-|-|
| Up, Down | the previous or next page |
| long Up, long Down | the first page of the previous or next page group, where a module has groups |
| Left, Right | module-specific. In modules with global pages, long Right goes to them and long Left returns |
| LS and RS together | open or close the general panel |
| buttons 1-8 | the eight soft keys under the screen, labelled on screen |

Encoders 1-4 edit the four controls on the page. Turning while pressing gives finer steps where a module supports it.

Where a CV input, or a module's own modulation, moves a control, an orange mark on the control's bar shows the moved value, and the value shown is the moved one. A preset stores the encoder position. The mark appears once the module runs (see above), in `chrs`, `rdio`, `strc`, `bard`, `gltc`, `brks`, `dexd` and the script modules ([Script editor](script-editor.md#cv)).

## The general panel

LS and RS pressed together open the general panel, which every module has. It holds the module's MIDI settings: MIDI channel, MIDI IN, MIDI OUT, Note In, and the MIDI automation that maps a CC, note or pressure to a parameter. A preset saves them. Inside `rack`, a module's compact view opens the panel with Up and Down pressed together.

### MIDI mappings

Learn maps a CC, a note or channel pressure to a control. Press Learn, turn the control's encoder, then send the message. A note drives the control by its velocity; its note off sets it to zero. A mapping answers only on the channel it was learned on.

A CC with no mapping moves a control by default. The module's controls take the CCs the MIDI spec leaves undefined, in the order the module declares them; `sfct` gives each track 11 controls instead:

| Controls | CCs |
|-|-|
| 1-18 | 14-31 |
| 19-36 | 102-119 |
| 37-42 | 85-90 |
| 43, 44 | 3, 9 |

In the script modules, `p1`..`p16` take CC 14-29; [cc-map.md](cc-map.md) lists every module's. A control with a mapping, and a CC with a mapping, leave this default. `prdt` and `csnd` have no default: their programs read CCs themselves. With two modules on one MIDI input, give each its own MIDI channel.

### CV mappings

A CV mapping drives one of the module's controls from an input jack. Most modules have generic jacks `CV 1` to `CV 8` after their own for this (`sfct` has `CV 1` to `CV 6`); a mapping can also use any of the module's other jacks. The script modules map their In 1-8.

1. Open the general panel and press Learn (button 1).
2. Close the panel (LS and RS) and turn the encoder of the control to map, on the module's page. Turn it: a press resets the control. The panel's top line, in yellow, then names the control.
3. Patch a cable into the jack. With a cable already in a `CV n` jack, move its CV instead, by 0.2 V or more: the first `CV n` jack to move is mapped. Other jacks map only as they are patched. The mapping appears in the panel's list: the control, the jack, `CV+` or `CV=`, the jack's number.

In the list, encoder 1 selects a mapping and Delete (button 5) removes it. For the selected mapping:

| Encoder | Sets |
|-|-|
| 2 | depth: at 1.00, 5 V spans the control's range |
| 3 | offset, as a fraction of the range |
| 4 | right: `CV=`, the CV replaces the control's value; left: `CV+`, it adds to it (the default) |

The CV is read once a block, about every 3 ms. While its jack is unpatched, the control plays its own value. The control's bar shows an orange mark where the CV has moved it; the knob itself does not move, and a preset saves the knob and the mapping. Only number controls take a mapping, not switches or lists. A control has one mapping, MIDI or CV.

## USB devices

The SSP's left USB port takes MIDI controllers and keyboards only through a powered USB hub. A USB keyboard needs a USB 2.0 hub: plugged in directly, or through a USB 1.1 hub, it is not detected.
