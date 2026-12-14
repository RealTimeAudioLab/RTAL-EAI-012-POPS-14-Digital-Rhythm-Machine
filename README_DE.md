# RealTimeAudioLab POPS-14

**V1.0.0 FINAL · 14. Dezember 2026 · Open-Source-Rhythmusmaschine**

![Release](https://img.shields.io/badge/release-V1.0.0_FINAL-126d78) ![License](https://img.shields.io/badge/license-GPL--3.0-blue)

[English](README.md) · [Firmware](firmware/README.md) · [Dokumentation](docs/README.md) · [SD-Bibliothek](sdcard_content/README.md) · [Hardware](schematic/HARDWARE.md)

![POPS-14 enclosure visualization](images/RTAL_POPS-14_Enclosure.jpg)

POPS-14 ist eine eigenständige digitale Rhythmusmaschine ohne Sample-Wiedergabe. Die ursprüngliche Integer-Percussion-Klangerzeugung und Rhythmuslogik bilden die Basis; RealTimeAudioLab hat daraus eine spielbare Standalone-Anwendung mit eigenem Stereo-Sounddesign, Touch-Sequencer, Song-Arrangements und vollständigem Live-Library-Workflow entwickelt. Das Ziel war ein musikalisches Instrument, nicht nur eine Portierung einer Engine.

## Sound-Demo

[![POPS-14 sound demo](images/RTAL_POPS-14_Startbild.jpg)](demo/RTAL_POPS-14_Sound_Demo.mp4)

[MP4 öffnen oder herunterladen](demo/RTAL_POPS-14_Sound_Demo.mp4) – 58,9 Sekunden, Originaldatei. GitHub zeigt je nach Oberfläche eine Vorschau oder den Download; kein automatischer Loop zugesichert.

## Downloads und Dokumentation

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

## Funktionsumfang

| Bereich | POPS-14 |
|---|---|
| Klangerzeugung | 14 samplefreie Integer-Percussion-Engines; Original- und EXT-Pfad |
| Audio | 44,1 kHz, Stereo-I2S, 256 Frames je Block |
| Bedienung | 480 × 272 kapazitiver Touch; Startbild im Flash |
| Sequencer | 14 Spuren, vier Variationen A–D, 16/32/64 Steps; GRID und EDIT |
| Erweiterungen | Probability, Ratchets, Swing, Polymeter, 64 sparse Level-/Pan-Locks |
| Arrangement | Bis zu 16 Song-Einträge mit je 1–16 Wiederholungen |
| Sounddesign | Engine-abhängig Pitch, Decay, Drive, Tone, Click, Body, Rate, Jitter; Level und Pan |
| Mixer und Effekte | Stereomixer, Mute/Solo; Phaser, Delay und Reverb in EXT |
| Presets | 512 Slots; 144 Factory-Einträge (8 intern + 136 SD) |
| Live-Recall | KIT an Audioblockgrenze; PATTERN/PERF/SONG an Variationsgrenze in EXT |
| MIDI | DIN und USB Device, Noten 53–66, 33 feste CCs, Program Change, Learn, interne/externe Clock |
| Plattform | ESP32-S3, JC4827W543; Audio auf Core 1, Control und Library auf Core 0 |
| Diagnose | SYS-Statistik, optionaler Live-Audit, standardmäßig stumme eigene Serial-Ausgaben |

## Installation und erste Schritte

1. [Hardware](schematic/HARDWARE.md) und [Build](schematic/BUILD.md) lesen. Die modifizierte Referenzplatine und Pinbelegung verwenden; nicht ungeprüft auf andere Revisionen übertragen.
2. Firmware-ZIP entpacken; gleichnamigen Arduino-Ordner und INO öffnen. ESP32 Core 3.3.11, 240 MHz, OPI PSRAM, Huge APP, LVGL 8.4 mit wirksamer `lv_conf.h`, Arduino_GFX, TAMC_GT911. Tatsächliche Flashgröße einstellen.
3. SD sichern; `/RTAL_POPS14` auf der Kartenwurzel anlegen bzw. vorhandene Bibliothek erhalten. [SD-Anleitung](sdcard_content/README.md) beachten.
4. ORIG: Rhythmus und A/B wählen, START. EXT: bei STOP LIB → PERF → F000 → LOAD, PAT → START. Für Songs LIB → SONG → S000 → LOAD, SONG → START.
5. Mit PAD oder MIDI Note 53–66 spielen. Die komplette MIDI-Tabelle ist in `docs` enthalten.

## Bedienoberfläche und musikalischer Workflow

Die folgenden Anwenderfotos dokumentieren Entwicklungsstände und sind den Funktionen zugeordnet; die Texte beschreiben FINAL.

### Originalrhythmen

Originalwiedergabe, Sektion A/B, Master- und Zusatzpercussion-Regler.

![Originalrhythmen](images/01_RTAL_POPS-14_Original_Rhythms.jpg)

### Instrumentenpads

Direkter Zugriff auf alle 14 Instrumente mit MIDI-Notennummern.

![Instrumentenpads](images/02_RTAL_POPS-14_Instrument_Pads.jpg)

### Pattern GRID

Vier Instrumentengruppen; 16 sichtbare Steps je Seite; A–D und Chain.

![Pattern GRID](images/04_RTAL_POPS-14_Pattern_Grid.jpg)

### Pattern EDIT

DRAW/STEP, Velocity, Akzent, Probability, Ratchets; ADV für Spurlänge und Locks.

![Pattern EDIT](images/11_RTAL_POPS-14_Pattern_Edit.jpg)

### Sounddesign

Engine-spezifische Klangbearbeitung und Vorhören in EXT.

![Sounddesign](images/05_RTAL_POPS-14_Sound_Edit.jpg)

### Stereomixer

Zwei Bänke mit je sieben Spuren, Level, Pan, Mute und Solo.

![Stereomixer](images/06_RTAL_POPS-14_Mixer.jpg)

### Smart Library

Ausgewählter und geladener Eintrag werden getrennt angezeigt. Das bestätigte FIX2-Foto entstand vor der goldenen symmetrischen FINAL-Slotanzeige.

![Smart Library](images/12_RTAL_POPS-14_Library_Name_Browser.jpg)

### Song-Arrangement

Einträge und Wiederholungen bei STOP bearbeiten; FINAL erlaubt Live-Songwechsel über LIB im EXT-Modus.

![Song-Arrangement](images/08_RTAL_POPS-14_Song.jpg)

### Performance und MIDI

Clock, Aufnahme, MIDI-Ausgabe, Probability, Ratchets und Learn.

![Performance und MIDI](images/09_RTAL_POPS-14_Performance.jpg)

### Effekte

Stereo-Phaser, Delay und Reverb; ORIG umgeht diese Kette.

![Effekte](images/10_RTAL_POPS-14_Effects.jpg)

### Systemdiagnose

Live-Statistik auf dem Display; dieses Entwicklungsfoto ist nicht das finale Audit-Ergebnis.

![Systemdiagnose](images/03_RTAL_POPS-14_System_Diagnostics.jpg)

## Live-Library: ohne Transport-Stopp

| Typ | Gespeichert | Wechsel bei EXT PLAY |
|---|---|---|
| KIT | Klang, Mixer und EFX | Audioblockgrenze |
| PATTERN | Pattern-Bank A–D, Timing und Locks | Nächste Variation |
| PERF | Kit, Pattern und Projektparameter | Nächste Variation; laufendes Song-Arrangement bleibt |
| SONG | Vollständiges Projekt einschließlich Arrangement | Nächste Variation; neuer Song startet bei Eintrag 1 |

Aktuelles Tempo und Clock bleiben beim Live-Wechsel erhalten. LOAD und HOLD SAVE stehen für alle vier Kategorien in EXT zur Verfügung. ORIG PLAY hat Einschränkungen; der Song-Editor selbst bleibt bei PLAY gesperrt. Kein Crossfade; größere Pegel- oder Klangänderungen können hörbar sein. SELECTED / LOADED und QUEUED / APPLIED unterscheiden Navigation und tatsächliche Übernahme. Der 12.800-B-PSRAM-Cache liest unbekannte Namen bedarfsgerecht; kein vollständiger SD-Scan beim Boot. P000–007 sind schreibgeschützt, SD-Slots beschreibbar. Vor SAVE sichern.

## MIDI und Synchronisation

DIN und USB Device empfangen OMNI; Sequencer-TX Noten auf Kanal 10 bei MIDI TX. CC32 wählt unabhängig je Eingang 0 KIT, 1 PATTERN oder 2 SONG; Program Change 0–127. PERF über GUI/Serial, kein zusätzlicher PC-Bank. CC14 wählt das Instrument, 33 feste CCs steuern Klang, Effekte, Tempo und Transport. CC22 und CC26 verwenden Eingabebereich 4–105 mit Begrenzung außerhalb. Clock verarbeitet FA/F8/FC, nicht FB Continue. CC105 START nur bei interner Clock; CC120 PANIC, CC123 Stop mit Ausklängen. [MIDI-Referenz](docs/MIDI_IMPLEMENTATION.md).

## Architektur und Entwicklungsarbeit

Die Originalwiedergabe bleibt ein eigener Pfad. EXT erweitert die Synthese um vorbereitete Koeffizienten, Stereo-Pan und framegetaktete Trigger. AUDIO (Core 1) besitzt die DSP-Zustände; CONTROL (Core 0) bereitet Befehle und GUI vor; LIBRARY (Core 0) verarbeitet SD-I/O. Daten werden an definierten Block- oder Variationsgrenzen übergeben. Projekt-Codec v3 speichert explizite Datensätze mit CRC, temporärer Datei und Sicherung. Der Effektpfad arbeitet ohne dynamische Allokation im Renderloop.

| Entwicklungsphase | Beitrag |
|---|---|
| Portierung | Ursprüngliche Integer-Percussion-Engine und Rhythmustabellen auf die Plattform übertragen; Touch, I2S, Pads und MIDI integriert |
| V0.3–V0.6 | Stereo-Sounddesign, vorbereitete Koeffizienten, eigener 14-Spur-Scheduler, Locks, Song-Speicherung, Effekte und Performance-Funktionen |
| V0.7A | Interner SRAM/DMA und PSRAM-Aufteilung, Touch-Single-Trigger, asynchroner SD-Task, Live-KIT-Recall |
| V0.8A | Quantisierter Pattern-Recall, Variations-/Transportlogik und Library-Workflow |
| V0.8B | 144 Factory-Einträge, 16 Stilfamilien, geprüfter Dateicodec und sicherer Installer |
| V0.9A | Individuelle 33 MIDI-CCs, GRID/EDIT, POPS-14-Startbild im Flash, Noten 53–66 und Serial Quiet Mode |
| V0.9B | System-Audit, blockbezogene Messung, gemeinsamer quantisierter KIT-/Pattern-/EFX-Performance-Recall |
| V0.9B FIX2/3 | Live-Songwechsel, bedarfsgerechter 512-Slot-Namenscache, SELECTED/LOADED und optische Browser-Politur |
| V1.0.0 RC1 → FINAL | Feature-Freeze, Freigabe auf Hardware durch Projektinhaber, reine Versionsänderung, Regressionstests und illustrierte zweisprachige Dokumentation |

## Validierung und Messnachweise

| Hardware-Audit | V0.9B FIX1 | V0.9B FIX2 |
|---|---:|---:|
| Audioblöcke | 44,326 | 15,391 |
| Dauer (s) | 257.316 | 89.345 |
| DSP Mittel / Maximum (µs) | 1,488 / 4,004 | 1,274 / 3,505 |
| PRE Mittel / Maximum (µs) | 1,556 / 4,112 | 1,335 / 3,593 |
| PRE-Zeitreserve | 29.2% | 38.1% |
| Gemeldete PRE-Misses / I2S-Fehler / Clips / Drops | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| Pattern-/Performance-/Song-Wechsel | 4 / 6 / 0 | 0 / 0 / 6 |
| EXT-PLAY-Blöcke mit allen drei EFX | 10,318 | 678 |
| Freier interner RAM am Ende (B) | 146,260 | 146,096 |
| Freier PSRAM am Ende (B) | 7,999,544 | 7,985,900 |

In beiden internen Clock-Audits zusammen: 59.717 Audioblöcke in 346,66 s ohne gemeldete PRE-Misses. Unterschiedliche Lasten und Stillstand in den Mittelwerten verhindern einen direkten Geschwindigkeitsvergleich. TOTAL enthält I2S-Wartezeit; die PRE-Grenze beträgt 5.804 µs. Der Audio- und Effektbetrieb ist repräsentativ getestet, nicht universell garantiert. Die optische LIB-Politur ist bestätigt, RC1 insgesamt freigegeben. FINAL änderte nur Versionskennungen; sieben native Regressionstests bestanden, 136 SD-Records byteidentisch rückkodiert. Kein neuer ESP32-Zielbuild oder FINAL-Hardwareaudit hier; einzelne USB-/MIDI-/externe Clock-/Live-SAVE-Tests sind nicht gesondert dokumentiert. [Validierungsbericht](firmware/validation/FINAL_VALIDATION.md).

## Dank und Lizenz

Ein besonderer Dank gilt **Joakim Eriksson** für die ursprüngliche Integer-Percussion-Synthese, die Rhythmustabellen und seine offen zugängliche Entwicklungsarbeit. Die sorgfältig dokumentierte Grundlage ermöglicht die eigenständige Weiterentwicklung zu POPS-14. Wir bedanken uns ausdrücklich für seinen Beitrag zur Open-Source-Audioentwicklung.

[Originalquelle und Projekt von Joakim Eriksson](https://github.com/joakimeriksson/orrery-fm1)

POPS-14 steht unter der **GNU General Public License v3.0** (GPL-3.0-only). Vollständiger [Lizenztext](LICENSE), [Urheberhinweise und Herkunft](firmware/RTAL_POPS14_V1_0_0_FINAL/CREDITS.md). Originale Herkunfts- und Lizenztexte bleiben unverändert, auch wenn sie historische Namen nennen. Keine Verbindung oder Empfehlung durch Dritte behauptet. Die Quelle ist vollständig verfügbar; kein vorkompiliertes BIN enthalten.
