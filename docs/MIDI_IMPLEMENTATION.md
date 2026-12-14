# RTAL POPS-14 — MIDI implementation — V1.0.0 FINAL

DIN and USB Device, OMNI as before. CC32 is only the Program Change bank, independently latched on DIN and USB (both default 0); invalid values ignored. All other CCs work regardless of bank. MIDI notes 53–66 in voice order;  Same mapping for DIN/USB receive, outgoing sequencer notes (channel 10), and PAD labels. Unmapped notes and Note On velocity zero do not trigger. Note Off does not cut one-shot tails. No fixed ORIG/EXT or REC ARM CC; use the touchscreen/serial. Original rhythms via GUI/serial only. PERF via LIB/serial only (live in EXT, quantized; no additional MIDI bank). EXT-only sound/mixer/FX behavior unchanged. MIDI clock RX/TX behavior unchanged; CC105 start only with internal clock (external start via FA/F8); CC105 below 64 and CC123 stop with tails, CC120 hard panic. Incoming CC104 values 0–3 select A–D, all other values ignored. Mute/solo toggle on each port's rising edge crossing 64, low rearms. CC14 updates SND, PAT track and MIX bank. Existing MIDI Learn remains per instrument/parameter, not banked. Existing allowed range 46–119 excluding all fixed CCs and reserved CC80–85,87. Conflicting old map entries are skipped on load and counted in Serial; remaining entries preserved. No automatic SD write; explicit SAVE MAP backs up existing valid old map. An assigned Learn CC cannot be overwritten with a different target without CLEAR MAP. Incompatible target sound parameters remain no-op as before. Existing asynchronous library single-job / busy protection and pattern-pending edit lock apply to MIDI as to GUI.

| Function | CC | Input / behavior |
|---|---:|---|
| Master Volume | 7 | 0–127 → 0–100 % |
| Master Tone Balance | 86 | 0–127 → 0–100 %; kein Panorama |
| Tambourine Level | 89 | 0–127 → 0–100 % |
| Quijada Level | 90 | 0–127 → 0–100 % |
| Guiro Level | 77 | 0–127 → 0–100 % |
| Original Section A/B | 78 | 0–63 = A, 64–127 = B |
| ORIG / EXT Mode | — | kein midi cc |
| Instrument Select | 14 | 14 Instrumente; siehe Instrumente |
| Pitch | 106 | −12 bis +12 Halbtöne |
| Decay | 109 | 50–150 % |
| Drive | 110 | 50–150 % |
| Tone | 111 | −12 bis +12 Halbtöne |
| Click | 112 | 0–150 % |
| Body | 115 | 0–150 % |
| Rate | 118 | 50–150 % |
| Jitter | 119 | 0–150 % |
| Level | 75 | 0–150 % |
| Pan | 76 | 0 links, 64 Mitte, 127 rechts |
| Tempo | 28 | 20–300 BPM |
| Pattern Chain | 52 | 0–42 OFF, 43–85 AB, 86–127 ABCD |
| Swing | 29 | 0–45 % |
| Variation A–D | 104 | Direkte Werte 0, 1, 2, 3 |
| Mute | 102 | Steigende Flanke ab 64; ausgewähltes Instrument |
| Solo | 103 | Steigende Flanke ab 64; ausgewähltes Instrument |
| Start / Stop | 105 | 0–63 STOP, 64–127 START |
| REC ARM | — | kein midi cc |
| Delay Mix | 20 | 0–100 % |
| Delay Time | 22 | 20–500 ms; input 4–105, clamp endpoints |
| Delay Feedback | 23 | 0–85 % |
| Phaser Mix | 30 | 0–100 % |
| Phaser Rate | 24 | 0–100 (ca. 0,1–4,1 Hz) |
| Reverb Mix | 26 | 0–100 %; input 4–105, clamp endpoints |
| Bank Select | 32 | Nur 0, 1, 2; siehe PC-Bänke |
| Panic | 120 | Stop und Stille |
| Stop mit Ausklängen | 123 | Stop ohne neue Trigger / stop with tails |

| CC32 | PC 0–127 |
|---:|---|
| 0 | KIT (also live, in both modes; extended sound heard in EXT) |
| 1 | PATTERN (live only in EXT at variation boundary; in STOP either mode, mode unchanged) |
| 2 | SONG (EXT live at next variation boundary; stopped full recall; ORIG PLAY blocked) |

CC22: 4=20 ms, 105=500 ms. CC26: 4=0%, 105=100%. Outside 4–105 values clamp to corresponding endpoint. Other continuous CCs retain V0.8B scaling. CC14 voice index floor(value*14/128). Notes / CC14 ranges:

| Instrument | Note | CC14 range |
|---|---:|---|
| BD | 53 | 0–9 |
| SD1 | 54 | 10–18 |
| SD2 | 55 | 19–27 |
| HH | 56 | 28–36 |
| CY1 | 57 | 37–45 |
| CY2 | 58 | 46–54 |
| CB | 59 | 55–63 |
| CO | 60 | 64–73 |
| LB | 61 | 74–82 |
| SB | 62 | 83–91 |
| CL | 63 | 92–100 |
| QU | 64 | 101–109 |
| GU | 65 | 110–118 |
| TA | 66 | 119–127 |

Hardware tests: verify all new controller assignments; CC22/26 at 0,4,54,105,127; CC14 all 14 voices; CC104 0–3; CC102/103 repeated 127 without 0, then 0/127; CC105 start and soft stop, CC120 hard panic, CC123 soft stop; invalid CC32 and separate ports; PC0/1/2 recalls while stopped and live; read/write old Learn map on backed-up SD; verify no effect from old CC25 / REC ARM; check FX only in EXT. RC1 overall approval is recorded; individual MIDI hardware checks are not separately evidenced. See SYSTEM_AUDIT.md.


## Realtime and Learn / Echtzeit und Learn

TX sends FA/F8/FC with MIDI TX enabled and internal clock; 24 PPQN. EXT sequencer TX notes use channel 10 and note-off scheduling. External clock locks to one input and starts on clock after FA. No FB Continue, USB Audio or USB Host. Learn maps eligible CC46–119 excluding fixed and reserved CC80–85,87 to available voice parameters. Explicit SAVE MAP/LOAD MAP at STOP; `MIDI_LEARN.rtal` and recovery files must be backed up.
