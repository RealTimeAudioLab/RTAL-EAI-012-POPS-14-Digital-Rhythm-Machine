# RealTimeAudioLab POPS-14

**V1.0.0 FINAL · 14 December 2026 · Open-source digital rhythm machine**

![Release](https://img.shields.io/badge/release-V1.0.0_FINAL-126d78) ![License](https://img.shields.io/badge/license-GPL--3.0-blue)

[Deutsch](README_DE.md) · [Firmware](firmware/README.md) · [Documentation](docs/README.md) · [SD library](sdcard_content/README.md) · [Hardware](schematic/HARDWARE.md)

![POPS-14 enclosure visualization](images/RTAL_POPS-14_Enclosure.jpg)

POPS-14 is an independent digital rhythm machine without sample playback. The original integer percussion engine and rhythm logic form the foundation; RealTimeAudioLab developed a playable standalone instrument with its own stereo sound design, touch sequencer, song arrangements and complete live library workflow. The aim was a musical instrument, not just an engine port.

## Sound demo

[![POPS-14 sound demo](images/RTAL_POPS-14_Startbild.jpg)](demo/RTAL_POPS-14_Sound_Demo.mp4)

[Open or download the MP4](demo/RTAL_POPS-14_Sound_Demo.mp4) – 58.9 seconds, original supplied file. GitHub may show a preview or download depending on interface; autoplay/loop is not guaranteed.

## Downloads and documentation

| Download / resource | File |
|---|---|
| Firmware source ZIP | [RTAL_POPS14_V1_0_0_FINAL.zip](firmware/RTAL_POPS14_V1_0_0_FINAL.zip) |
| Browsable source | [Arduino sketch](firmware/RTAL_POPS14_V1_0_0_FINAL/) |
| SD factory library ZIP | [RTAL_POPS14_FACTORY_LIBRARY.zip](sdcard_content/RTAL_POPS14_FACTORY_LIBRARY.zip) |
| Individual SD files | [RTAL_POPS14](sdcard_content/RTAL_POPS14/) |
| User manual | [DE PDF](docs/POPS14_Manual_DE.pdf) · [DE DOCX](docs/POPS14_Manual_DE.docx) · [EN PDF](docs/POPS14_Manual_EN.pdf) · [EN DOCX](docs/POPS14_Manual_EN.docx) |
| DSP reference | [DE PDF](docs/POPS14_DSP_DE.pdf) · [DE DOCX](docs/POPS14_DSP_DE.docx) · [EN PDF](docs/POPS14_DSP_EN.pdf) · [EN DOCX](docs/POPS14_DSP_EN.docx) |
| Hardware reference | [DE PDF](docs/POPS14_Hardware_DE.pdf) · [DE DOCX](docs/POPS14_Hardware_DE.docx) · [EN PDF](docs/POPS14_Hardware_EN.pdf) · [EN DOCX](docs/POPS14_Hardware_EN.docx) |
| MIDI implementation | [XLSX](docs/POPS14_MIDI_Reference.xlsx) · [PDF](docs/POPS14_MIDI_Reference.pdf) · [Markdown](docs/MIDI_IMPLEMENTATION.md) |
| Factory catalog | [XLSX](docs/POPS14_Factory_Catalog.xlsx) · [PDF](docs/POPS14_Factory_Catalog.pdf) |
| Full documentation ZIP | [RTAL_POPS14_V1_0_0_FINAL_DOCUMENTATION.zip](RTAL_POPS14_V1_0_0_FINAL_DOCUMENTATION.zip) |
| Release notes & hashes | [Release notes](RELEASE_NOTES.md) · [SHA256](SHA256SUMS.txt) |

## Features

| Feature | POPS-14 |
|---|---|
| Sound generation | 14 sample-free integer percussion engines; original and extended paths |
| Audio | 44.1 kHz, stereo I2S, 256-frame processing blocks |
| Interface | 480 × 272 capacitive touch; flash-resident startup artwork |
| Sequencer | 14 tracks, four A–D variations, 16/32/64 steps; GRID and EDIT |
| Advanced sequencing | Probability, ratchets, swing, polymeter, 64 sparse level/pan locks |
| Arrangement | Up to 16 song entries, each 1–16 repeats |
| Sound design | Engine-dependent pitch, decay, drive, tone, click, body, rate, jitter; level and pan |
| Mixer and FX | Stereo mixer, mute/solo; phaser, delay and reverb in EXT |
| Storage | 512 slots; 144 factory entries (8 built-in + 136 SD) |
| Live recall | KIT at audio block boundary; PATTERN/PERF/SONG at next variation boundary in EXT |
| MIDI | DIN and USB Device, notes 53–66, 33 fixed CCs, Program Change, MIDI Learn, internal/external clock |
| Platform | ESP32-S3, JC4827W543; Audio on core 1, Control and Library on core 0 |
| Diagnostics | SYS statistics, optional serial live audit, quiet boot/application logs by default |

## Installation and first steps

1. Read [hardware](schematic/HARDWARE.md) and [build instructions](schematic/BUILD.md). Use the modified reference board and pin assignment; do not assume other revisions are identical.
2. Extract the firmware ZIP; open the matching Arduino folder and INO. ESP32 Core 3.3.11, 240 MHz, OPI PSRAM, Huge APP, LVGL 8.4 with effective supplied `lv_conf.h`, Arduino_GFX, TAMC_GT911. Select actual flash size.
3. Back up SD; create `/RTAL_POPS14` on the card root or keep an existing library. Follow the [SD instructions](sdcard_content/README.md).
4. ORIG: select rhythm and A/B, then START. EXT: at STOP, LIB → PERF → F000 → LOAD, PAT → START. For songs use LIB → SONG → S000 → LOAD, SONG → START.
5. Play PAD or MIDI notes 53–66. The complete MIDI reference is in `docs`.

## Interface and musical workflow

The following user-supplied photographs document development builds; descriptions refer to FINAL.

### Original rhythms

Original playback, section A/B, master and extra percussion controls.

![Original rhythms](images/01_RTAL_POPS-14_Original_Rhythms.jpg)

### Instrument pads

Direct access to all fourteen instruments with exact MIDI note numbers.

![Instrument pads](images/02_RTAL_POPS-14_Instrument_Pads.jpg)

### Pattern GRID

Four instrument groups; sixteen steps per visible page; A–D and chain controls.

![Pattern GRID](images/04_RTAL_POPS-14_Pattern_Grid.jpg)

### Pattern EDIT

DRAW/STEP editing, per-step velocity, accent, probability and ratchets; ADV for track length and locks.

![Pattern EDIT](images/11_RTAL_POPS-14_Pattern_Edit.jpg)

### Sound design

Engine-specific editing and audition in EXT.

![Sound design](images/05_RTAL_POPS-14_Sound_Edit.jpg)

### Stereo mixer

Two banks of seven tracks, level, pan, mute and solo.

![Stereo mixer](images/06_RTAL_POPS-14_Mixer.jpg)

### Smart library

Selected and loaded presets are independent. This confirmed FIX2 screen predates the final symmetrical gold slot display.

![Smart library](images/12_RTAL_POPS-14_Library_Name_Browser.jpg)

### Song arrangement

Edit entries and repeats at STOP; live song recall from LIB is available in FINAL EXT PLAY.

![Song arrangement](images/08_RTAL_POPS-14_Song.jpg)

### Performance and MIDI

Clock, recording, MIDI output, probability, ratchets and learn.

![Performance and MIDI](images/09_RTAL_POPS-14_Performance.jpg)

### Effects

Stereo phaser, delay and reverb; original path bypasses this chain.

![Effects](images/10_RTAL_POPS-14_Effects.jpg)

### System diagnostics

Live display statistics; this development photograph is not the final audit result.

![System diagnostics](images/03_RTAL_POPS-14_System_Diagnostics.jpg)

## Live library: without stopping transport

| Type | Stored | Recall in EXT PLAY |
|---|---|---|
| KIT | Sound, mixer and effects | Audio block boundary |
| PATTERN | Pattern bank A–D, timing and locks | Next variation |
| PERF | Kit, pattern and project parameters | Next variation; keep active arrangement |
| SONG | Full project including arrangement | Next variation; new song starts at entry 1 |

Live recalls preserve current tempo and clock. LOAD and HOLD SAVE are supported for all four categories in EXT. ORIG PLAY has restrictions; the song editor remains locked during PLAY. No crossfade; substantial level or sound changes may be audible. SELECTED / LOADED and QUEUED / APPLIED distinguish browsing and actual commits. The 12,800-byte PSRAM cache reads unknown names on demand, not with a full boot scan. P000–007 are protected; SD slots are writable. Back up before SAVE.

## MIDI and synchronization

DIN and USB Device receive OMNI; sequencer note TX on channel 10 when MIDI TX is enabled. CC32 selects 0 KIT, 1 PATTERN or 2 SONG per input; Program Change 0–127. PERF uses GUI/serial, not an extra PC bank. CC14 selects the instrument; 33 fixed CCs control sound, effects, tempo and transport. CC22 and CC26 use input range 4–105 with clamping outside it. Clock supports FA/F8/FC, not FB Continue. CC105 START only with internal clock; CC120 PANIC, CC123 stop with tails. See [MIDI reference](docs/MIDI_IMPLEMENTATION.md).

## Architecture and engineering

Original playback remains a dedicated path. EXT adds prepared coefficients, stereo pan and frame-clocked triggers. AUDIO (core 1) owns DSP state; CONTROL (core 0) prepares commands and UI; LIBRARY (core 0) handles SD I/O. Data commits at defined block or variation boundaries. Project codec v3 stores explicit records with CRC, temporary file and backup. The effect render path uses no dynamic allocation.

| Stage | Engineering contribution |
|---|---|
| Early port | Original integer percussion core and rhythm tables ported; touch and I2S integration, direct instrument pads and MIDI input |
| V0.3–V0.6 | Extended stereo sound design, per-voice prepared coefficients, 14-track scheduler, parameter locks, arrangement storage, effects, MIDI and workflow integration |
| V0.7A | Memory allocation and DMA reservations, PSRAM placement, touch single-trigger filtering, separated asynchronous SD task, non-stopping kit recall |
| V0.8A | Quantized pattern recall and workflow, variation/transport handling, asynchronous library |
| V0.8B | 144 factory entries, 16 style families, validated explicit record codec and safe installer |
| V0.9A | 33 user-defined CC assignments, GRID/EDIT, branding and flash-resident startup artwork, note range 53–66 and quiet serial defaults |
| V0.9B | Final system audit, block-level measurement, quantized joint kit/pattern/effect performance recall |
| V0.9B FIX2/3 | Live song recall, lazy 512-slot name cache, selected/loaded distinction and polished slot-navigation layout |
| V1.0.0 RC1 → FINAL | Feature freeze, hardware owner approval, version-only source release, native regression records and bilingual illustrated documentation |

## Validation and measured evidence

| Hardware audit | V0.9B FIX1 | V0.9B FIX2 |
|---|---:|---:|
| Audio blocks | 44,326 | 15,391 |
| Duration (s) | 257.316 | 89.345 |
| DSP average / peak (µs) | 1,488 / 4,004 | 1,274 / 3,505 |
| PRE average / peak (µs) | 1,556 / 4,112 | 1,335 / 3,593 |
| PRE peak headroom | 29.2% | 38.1% |
| Reported PRE misses / I2S errors / clips / drops | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| Pattern / performance / song applies | 4 / 6 / 0 | 0 / 0 / 6 |
| EXT playing blocks with all three FX enabled | 10,318 | 678 |
| Free internal RAM at end (B) | 146,260 | 146,096 |
| Free PSRAM at end (B) | 7,999,544 | 7,985,900 |

Both internal-clock audits total 59,717 audio blocks over 346.66 s without reported PRE misses. Different workloads and idle periods in averages prevent a direct speed comparison. TOTAL includes I2S waiting; the PRE budget is 5,804 µs. Audio and effects were tested representatively, not universally guaranteed. LIB UI polish was confirmed and RC1 approved overall. FINAL changed only version identifiers; seven native regression suites passed and 136 SD records round-tripped byte-identically. No fresh ESP32 target build or FINAL hardware audit here; individual USB/MIDI/external-clock/live-save tests are not separately documented. See [validation](firmware/validation/FINAL_VALIDATION.md).

## Acknowledgements and license

Special thanks to **Joakim Eriksson** for the original integer percussion synthesis, rhythm tables and openly available engineering work. His carefully documented foundation made the independent evolution into POPS-14 possible. We sincerely appreciate his contribution to open-source audio development.

[Original source and Joakim Eriksson’s project](https://github.com/joakimeriksson/orrery-fm1)

POPS-14 is released under the **GNU General Public License v3.0** (GPL-3.0-only). See [full license](LICENSE) and [credits and provenance](firmware/RTAL_POPS14_V1_0_0_FINAL/CREDITS.md). Original provenance and license notices are retained unchanged, including historical names. No third-party affiliation or endorsement implied. Full source is available; no precompiled BIN is included.
