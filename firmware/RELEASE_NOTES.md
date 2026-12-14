# POPS-14 V1.0.0 FINAL — Release notes

**14 December 2026 | Official source release | GNU General Public License v3.0**

POPS-14 is a sample-free, 14-engine digital rhythm machine with original and extended modes, touch pattern/song sequencing, a stereo mixer and three effects. It includes a complete live library and MIDI control on the ESP32-S3.

## Highlights
- Original integer percussion synthesis with RTAL stereo EXT sound design.
- Four A–D pattern variations, 16/32/64 steps, probability, ratchets, swing, local track lengths and sparse level/pan locks.
- Song arrangements with up to 16 entries, live KIT/PATTERN/PERF/SONG recall, 512-slot smart browser and 144 factory entries.
- DIN/USB Device MIDI, notes 53–66, 33 CC assignments, CC32 banks 0–2, MIDI Learn and internal/external clock.
- Flash-resident startup artwork, quiet serial default, SYS statistics and optional live audit.
- RC1 owner approval and confirmed library layout; FINAL is version-only, with professional DE/EN illustrated documentation.

## Release assets
- `RTAL_POPS14_V1_0_0_FINAL.zip` — complete source release, updated README, license and recorded validation
- `RTAL_POPS14_FACTORY_LIBRARY.zip` — 136 individual SD presets, catalog and safe installer
- `RTAL_POPS14_V1_0_0_FINAL_DOCUMENTATION.zip` — illustrated manuals and references, editable DOCX/XLSX and PDF
- `RTAL_POPS-14_Sound_Demo.mp4` — provided sound demo
- `SHA256SUMS.txt` — archive and demo integrity hashes

The source code and factory preset payloads are unchanged from approved FINAL; ZIP hashes change with documentation packaging. Previous hardware audits (59,717 blocks total) had zero reported PRE misses, I2S errors and clips. Seven native FINAL suites passed. No fresh target compile/flash or exact FINAL hardware measurement was performed here; individual external clock, USB enumeration/data, live save and song PC tests are not separately documented. No compiled BIN or USB Audio/Host. No FB Continue. Recall is not crossfaded and ORIG bypasses EXT effects. Public name clearance is not asserted.

## Acknowledgements
Special thanks to **Joakim Eriksson** for publishing the original integer percussion synthesis and rhythm tables. His open development work made this independent project possible. [Original source](https://github.com/joakimeriksson/orrery-fm1). Original licensing and source provenance are retained.
