# POPS-14 — BUILD

V1.0.0 FINAL · Build and commissioning / Kompilierung und Inbetriebnahme

> Read [HARDWARE.md](HARDWARE.md) before powering or modifying the board. The actual schematic and reset modification PDFs are supplied separately by the project owner in this folder.

## 1. Software setup / Software einrichten

- Arduino IDE 2.3.10 as referenced in the supplied schematic; ESP32 Arduino core 3.3.11.
- Install Arduino_GFX, LVGL 8.4 and TAMC_GT911. Exact additional library version pins are not part of this source package.
- Activate the included `lv_conf.h` in the actually used LVGL installation. Avoid conflicting config files.
- Open the [firmware source ZIP](../firmware/RTAL_POPS14_V1_0_0_FINAL.zip); extract the complete folder and open `RTAL_POPS14_V1_0_0_FINAL.ino` in `RTAL_POPS14_V1_0_0_FINAL`.

## 2. Board options / Board-Einstellungen

| Option | Value |
|---|---|
| Target | ESP32-S3 board matching physical flash/PSRAM |
| CPU | 240 MHz |
| PSRAM | OPI PSRAM |
| Flash capacity | Actual installed flash, not guessed |
| Partition | Huge APP |
| USB | USB-OTG / TinyUSB (`ARDUINO_USB_MODE=0`) |
| USB startup | Descriptor setters must run before automatic stack ownership; verify host enumeration |
| Core Debug Level | None |
| Serial diagnostics | 115200 baud |

Use your known-good configuration. Compile and upload to the correct port. Do not erase the whole flash unless needed. The SD filesystem is independent of Arduino upload. No fresh target compile or binary is included here.

Bewährte Board-Einstellungen beibehalten, tatsächliche Flashgröße wählen. Kompilieren und auf den richtigen Port laden. Ein vollständiges Flash-Erase ist für eine bestehende funktionierende Installation nicht erforderlich. USB-Gerätename und Datenverkehr am Host prüfen.

## 3. SD / Factory library

Back up existing files. Copy `RTAL_POPS14` to the SD root, or keep an existing folder. Use the [safe installation guide](../sdcard_content/README.md). Do not merge conflicting slots or recovery files without backup.

## 4. Commissioning checklist / Abnahme

| Check | Expected result |
|---|---|
| Cold and warm boot | Splash and responsive UI, no stripes/cross |
| Audio | PAD triggers audible stereo output; no recurring I2S errors |
| Touch | One operation per press; +/- navigation and long-press repeat |
| SD | Library names, CHECK and LOAD; selected/loaded distinction |
| EXT playback | Live kit, pattern, performance and song recall; no transport stop |
| MIDI | Real DIN/USB note and CC RX, note TX, CC32 and PC banks; verify external clock separately |
| Save | Test in unused slot; back up existing presets |
| Serial | Quiet after boot except platform output; SYS available |

Live audit: `debug 1` → `audit start` → `debug 0`; run musical test; `debug 1` → `audit stop` → `debug 0`. Record AUDIT RESULT, COVERAGE, STACK and MEM. PRE budget 5804 µs. Review [validation record](../firmware/validation/FINAL_VALIDATION.md) and [system audit](../firmware/RTAL_POPS14_V1_0_0_FINAL/SYSTEM_AUDIT.md). RC1 is approved overall; exact FINAL target and individual interface tests are not separately evidenced in this release packaging.
