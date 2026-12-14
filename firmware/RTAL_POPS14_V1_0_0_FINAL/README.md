# RealTimeAudioLab POPS-14 V1.0.0 FINAL

**Standalone firmware source / eigenständiger Firmware-Quellcode · 14.12.2026**

![Startup artwork](../assets/POPS14_SPLASH_480x272.png)

14 sample-free percussion engines, ORIG/EXT, stereo design, GRID/EDIT, patterns and songs, complete live library, DIN and USB Device MIDI.

## Build configuration / Build-Konfiguration

| Setting | Reference configuration |
|---|---|
| Arduino IDE | 2.3.10 (reference schematic) |
| ESP32 board package | 3.3.11 |
| CPU | 240 MHz |
| PSRAM | OPI PSRAM enabled |
| Partition | Huge APP; select actual flash capacity |
| Display / touch | Arduino_GFX, LVGL 8.4, TAMC_GT911 |
| LVGL | Use supplied `lv_conf.h` in the actual library location; ensure PSRAM allocator configuration is effective |
| USB | USB-OTG / TinyUSB, `ARDUINO_USB_MODE=0`; Device only |
| Core Debug Level | None |
| Serial commands | 115200 baud, quiet by default |
| I2S | BCLK GPIO16, WS GPIO15, DOUT GPIO7 |
| DIN MIDI | RX GPIO17, TX GPIO18, 31250 baud |
| SD | SPI SCK12/MISO13/MOSI11/CS10, 8 MHz |

Do not select a flash capacity that does not match your module. Keep USB automatic boot initialization from taking ownership before descriptor setters run; check the actual host device and MIDI data. Library versions other than LVGL 8.4 are not pinned in the source release; use the known working installed versions. No fresh target build was performed in this packaging step.

Die tatsächliche Flashgröße des Moduls auswählen. Die mitgelieferte `lv_conf.h` muss in der verwendeten LVGL-Installation wirksam sein. USB-Initialisierung vor `setup` kann die Produktnamen-Konfiguration verhindern; Enumeration und Datenverkehr am PC prüfen. Nicht alle Bibliotheksversionen sind im Quellstand festgeschrieben; bewährte Installation verwenden. Kein neuer Zielbuild in diesem Dokumentationsschritt.

## First boot / Erststart

1. Back up SD / SD-Karte sichern; use `/RTAL_POPS14/` directly at the card root. No automatic migration or overwrite.
2. Disconnect supply before wiring. Use the modified JC4827W543 configuration and verified GPIO5 LCD reset wiring. The 220 Ω link, retained 10 kΩ/1 µF network and open-drain timing are required for this reference board. Do not copy blindly to other revisions.
3. Open `RTAL_POPS14_V1_0_0_FINAL.ino` inside the identically named folder. Select the matching board, settings and port, compile, then upload. No full flash erase required for the established installation.
4. After splash, test PAD audio and touch, SD library, ORIG rhythms, EXT PAT/SONG, DIN/USB MIDI. For first song use LIB → SONG → S000 → LOAD at STOP, then SONG → START.

## Architecture / Architektur

| Module | Responsibility |
|---|---|
| `mp_engine.c`, `mp_engine.h`, `mp_tables.h` | Original integer percussion synthesis and rhythm data; preserved provenance |
| `MPDesign.h`, `MPDesignDSP.h`, `MPAdapter.h` | Control-rate coefficient preparation, stereo rendering and audio ownership / recall |
| `MPSeq.h`, `MPPatternUI.h`, `MPWorkflow.h` | 14-track frame scheduler, pattern editor and quantized workflow |
| `MPFX.h` | Phaser, delay and reverb in EXT; PSRAM delay buffer |
| `MPProject.h`, `MPStore.h`, `MPLibraryNames.h` | Explicit CRC-checked SD records, safe storage, name cache |
| `MPMidiMap.h`, `MPPerformance.h`, `MPLearnStore.h` | Fixed MIDI mapping, clock estimation, learn and persistent map |
| `MPTouchInput.h`, `Board.cpp`, `PINS_JC4827W543.h` | Touch filtering, board init, wiring, display and SD |
| `MPApp.cpp`, `MPAudit.h`, `MPSerialDebug.h` | Audio/control/library tasks, GUI, serial and live audit |
| `POPS14Splash.h` | Flash-resident RGB565 start artwork, no SD dependency |

Audio core 1 processes stereo blocks at 44,100 Hz / 256 frames. Control and Library run on core 0. KIT commits at a block boundary; PATTERN/PERF/SONG in EXT at a variation boundary. No crossfade; keep headroom and avoid simultaneous conflicting transactions.

## MIDI and workflow / MIDI und Workflow

- Notes 53–66; OMNI input, sequencer note TX channel 10 when MIDI TX enabled.
- 33 fixed CCs; CC32 values 0 KIT, 1 PATTERN, 2 SONG, independently per port. PERF via LIB/serial.
- Live recalls preserve current tempo and clock; stopped project recall restores saved settings. ORIG bypasses EXT effects. MIDI Continue (FB) is not implemented.
- Serial application logs are OFF by default. `debug 1` enables, `debug 0` silences; `mem` and `touch` diagnose. For live audit: `debug 1`, `audit start`, `debug 0`; after exercise `debug 1`, `audit stop`, `debug 0`. ROM/library logs may still appear.

## Verification / Validierung

Release owner confirmed the browser layout and approved RC1 overall on 14.12.2026. FINAL is a version-only derivative of RC1. The seven recorded native suites passed; 136 SD records round-tripped byte-identically and 8 internal kits were verified. Previous live audits (FIX1/FIX2) totaled 59,717 blocks with zero reported PRE misses. No fresh ESP32 compile/flash or FINAL hardware audit was performed here. USB enumeration/data, external MIDI clock, individual live saves and live song PC are not separately documented. No compiled BIN included. Source and factory payloads remain unchanged by the GitHub documentation update.

Die Freigabe betrifft den Gesamtstand RC1; Messwerte aus FIX1/FIX2 werden nicht als neue FINAL-Messung ausgegeben. Kein neuer DSP-Benchmark, kein vorkompiliertes BIN. Die exakten Einschränkungen und Prüfprotokolle stehen im Validierungsordner.

See [MIDI implementation](MIDI_IMPLEMENTATION.md), [hardware acceptance](SYSTEM_AUDIT.md), [validation record](../validation/FINAL_VALIDATION.md), [release notes](../RELEASE_NOTES.md), [full credits](CREDITS.md) and [LICENSE](LICENSE).

## Credits / Dank

Special thanks / Besonderer Dank: **Joakim Eriksson**, original integer percussion engine and rhythm tables. [Original source](https://github.com/joakimeriksson/orrery-fm1). Complete source provenance and original notices are preserved in CREDITS.md and licensing files. GNU General Public License v3.0 (GPL-3.0-only).
