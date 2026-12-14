# POPS-14 — Factory Library

**V1.0.0 FINAL · 144 factory entries · 136 individual SD records**

[Download ZIP](RTAL_POPS14_FACTORY_LIBRARY.zip) · [Browse SD content](RTAL_POPS14/) · [CSV catalog](CATALOG.csv) · [XLSX catalog](../docs/POPS14_Factory_Catalog.xlsx) · [PDF catalog](../docs/POPS14_Factory_Catalog.pdf)

## Content / Inhalt

| Category | On SD | In firmware | Free allocation suggestion |
|---|---|---|---|
| KITS | P008–P031 (24) | P000–P007 (8) | P032–P127 |
| PATTERNS | B000–B063 (64 banks) | — | B064–B127 |
| PERFORMANCES | F000–F031 (32) | — | F032–F127 |
| SONGS | S000–S015 (16) | — | S016–S127 |

512 slots in total; 144 factory entries. Only the eight built-in kits are protected; every SD factory slot is writable. The free ranges are allocation suggestions, not restrictions. Original RTAL sound designs and style-inspired rhythms; no sample recordings or claim of historically exact patterns. The sixteen families are BOSSA, SAMBA, RUMBA, CHA CHA, MAMBO, BEGUINE, ELECTRO, SYNTHPOP, MINIMAL, DOWNTEMPO, BERLIN, SPACE DISCO, AMBIENT, CINEMATIC, POLYMETRIC and GENERATIVE as named in the catalog (see actual catalog for exact groups). Each style family contains four pattern banks: GROOVE, SPARSE, LIFT and LONG. The catalog is authoritative for assignments. Songs contain self-contained project snapshots; no streaming or external kit dependency.

## Directory layout / Ordnerstruktur

```text
SD card root/
└── RTAL_POPS14/
    ├── KITS/          P008.rtal … P031.rtal
    ├── PATTERNS/      B000.rtal … B063.rtal
    ├── PERFORMANCES/  F000.rtal … F031.rtal
    └── SONGS/         S000.rtal … S015.rtal
```

The full v3 record is 7,929 bytes; header, type, length, payload and CRC are validated. Temporary/backup files and optional `MIDI_LEARN.rtal` are user data. Do not copy the outer ZIP or documentation directory to SD; copy the contained `RTAL_POPS14` directory.

## Installation — Deutsch

1. Wiedergabe stoppen, Gerät ausschalten, SD-Karte am PC sichern. `.rtal`, `.bak`, `.tmp` und MIDI-Learn-Daten erhalten.
2. ZIP entpacken. Bei leerer Karte den Ordner `RTAL_POPS14` direkt an die Kartenwurzel kopieren. Bestehende POPS-14-Library nicht erneut installieren, wenn sie bereits vollständig ist.
3. Bei vorhandenen Presets `python install_safe.py E:/` (Windows-Beispiel) als Vorschau ausführen, anschließend nur bei gewünschtem Ergebnis `python install_safe.py E:/ --apply`. Das Skript überspringt vorhandene Slot-/Recovery-Dateien. Laufwerk anpassen. Alternativ nur fehlende Dateien manuell kopieren. Bei einer Altinstallation mit früherem Ordnernamen vorab sichern und den alten Ordner manuell in `RTAL_POPS14` umbenennen bzw. Konflikte auflösen. Keine automatische Migration.
4. Karte sicher auswerfen, einsetzen, starten. LIB → gewünschte Kategorie wählen, Name abwarten, CHECK/LOAD. Für Song: bei STOP S000 laden, SONG → START. Für Pattern: bei STOP F000 laden, PAT → START.
5. In EXT PLAY KIT an Blockgrenze, PATTERN/PERF/SONG an Variationsgrenze. Aktuelles Tempo bleibt erhalten. Freien Slot und SAVE NAME prüfen, bevor HOLD SAVE betätigt wird.

## Installation — English

1. Stop playback, switch off, back up the mounted SD card. Keep `.rtal`, `.bak`, `.tmp` and MIDI learn data.
2. Extract the ZIP. On an empty card copy the contained `RTAL_POPS14` directory to the card root. An existing complete POPS-14 library needs no reinstall.
3. For an existing library run `python install_safe.py E:/` as a dry run, then `python install_safe.py E:/ --apply` only after review. Adapt the drive path. Existing slot and recovery files are skipped. Alternatively copy missing files manually. For an older installation using a previous directory name, back up and manually rename/reconcile it to `RTAL_POPS14`; no automatic migration.
4. Safely eject, insert and boot. Select category on LIB, wait for name, CHECK/LOAD. For songs load S000 stopped then SONG → START. For patterns load F000 stopped then PAT → START.
5. During EXT PLAY, KIT recalls at an audio block boundary; PATTERN/PERF/SONG at a variation boundary. Live tempo is retained. Verify unused destination and SAVE NAME before HOLD SAVE.

## Catalog and validation / Katalog und Prüfung

`CATALOG.csv` uses category 0 KIT, 1 PATTERN, 2 PERF, 3 SONG. `kit_source` is a numeric kit source (-1 for pattern); BPM=0 for KIT means tempo is not recalled. Factory preset payloads are byte-identical to the approved release. Native codec validation covered all 136 records and 8 built-in kits; all SD files round-tripped byte-identically. Short native rendering covered 13,762,560 stereo frames; not exhaustive listening, target timing or SD endurance. FIX1/FIX2 logs show selected successful recalls. Live saves and all individual MIDI/clock tests are not separately evidenced.

GNU General Public License v3.0 (GPL-3.0-only). Original credits and licensing retained; special thanks to Joakim Eriksson for the original percussion core and rhythm tables. [Original source](https://github.com/joakimeriksson/orrery-fm1). See [CREDITS.md](CREDITS.md) and [LICENSE](LICENSE).
