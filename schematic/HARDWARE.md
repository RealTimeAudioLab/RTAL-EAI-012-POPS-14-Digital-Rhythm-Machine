# POPS-14 — HARDWARE

V1.0.0 FINAL · Reference wiring / Referenzverdrahtung

The reference is the modified JC4827W543 ESP32-S3 board with 480 × 272 capacitive display. The firmware pin definitions are authoritative for this build; compare the owner-supplied schematic and hardware modification PDFs before work. Those PDFs are deliberately not recreated or redistributed by this documentation package. The optional ADC depicted in the reference schematic is not used by POPS-14.

## Signal assignment / Pinbelegung

| Subsystem | Signals | GPIO / specification |
|---|---|---|
| Stereo I2S DAC | BCLK / WS / DOUT | 16 / 15 / 7; Philips; 32-bit container |
| DIN MIDI | RX / TX | 17 / 18; 31250 baud |
| LCD QSPI | CS / SCK / D0 / D1 / D2 / D3 | 45 / 47 / 21 / 48 / 40 / 39; 32 MHz |
| LCD | BL / hardware reset | 1 / 5 |
| GT911 | SDA / SCL / INT / RES | 8 / 4 / 3 / 38 |
| SD SPI | SCK / MISO / MOSI / CS | 12 / 13 / 11 / 10; 8 MHz |
| USB | Native device | USB-OTG / TinyUSB |
| Audio timing | sample rate / block | 44.1 kHz / 256 frames |

Sources: [PINS_JC4827W543.h](../firmware/RTAL_POPS14_V1_0_0_FINAL/PINS_JC4827W543.h), Board.cpp, MPApp.cpp; owner-supplied schematic reference V1.0.1, pp. 1–2 and hardware modification notes DE/EN pp. 2–6.

## Display reset / Display-Reset

The reference board retains the RSTI RC network: R10 = 10 kΩ to 3.3 V, C35 = 1 µF to GND. Remove R25 to free GPIO5 and connect GPIO5 through 220 Ω to the R10/C35 node. Firmware drives open drain LOW for 50 ms, then releases for 150 ms before display initialization. HIGH means release, not push-pull drive. GPIO5 must not serve another purpose on this modified board. The modification addresses observed startup stripes/cross; the exact internal controller fault was not proven. The removal of R20–R23 to free GPIO41/42 is a separate optional expansion and is not required for LCD reset.

Vor Arbeiten USB, Versorgung und ggf. Akku vollständig trennen, ESD-Schutz verwenden. Platinenrevision, Bauteilaufdruck und elektrische Netze prüfen. Nach Umbau Durchgang, Widerstand und Kurzschlüsse nach GND/3,3 V kontrollieren. Die beschriebene Modifikation ist keine allgemeine Freigabe für andere Boardrevisionen. Siehe die separat beigefügten Original-PDFs.

## Audio and MIDI / Audio und MIDI

Use a suitable stereo I2S DAC module, verify its actual supply and common ground. Do not assume the optional ADC is required. DIN MIDI input uses an appropriate optocoupler interface, with the supplied reference showing 6N138 and an alternative PC900 circuit; use verified component values and 3.3 V output logic as shown. Do not wire DIN directly to GPIO. Native USB is MIDI Device only; no USB audio or host implementation.

## Verification / Prüfung

Test cold/warm start, touch, SD, stereo audio, DIN and USB separately. If the screen has stripes or a cross, inspect the reset path, R25, supply and signal levels before changing firmware. See [BUILD.md](BUILD.md) and the [DE hardware reference](../docs/POPS14_Hardware_DE.pdf) / [EN reference](../docs/POPS14_Hardware_EN.pdf).
