# RTAL POPS-14 V1.0.0 FINAL — Hardware acceptance record

The FIX1 and FIX2 live measurements passed under internal clock. On 2026-12-14 the user confirmed LIB BROWSER UI POLISH on hardware and explicitly approved V1.0.0 RC1 for FINAL. This is overall acceptance, not individual confirmation of every A–J test. The FINAL is a version-only source derivative of RC1. No fresh ESP32 target compile/flash or measured FINAL hardware audit was performed here. Actual USB device enumeration/RX/TX, external clock, live saves and live Song Program Change were not separately evidenced in the supplied logs. Public name clearance remains open. No compiled BIN or Firmware Manager package. No general DSP stress series is required unless a new issue appears. Record OK / FAIL / NOT TESTED; an untested item is not a pass.

| Test | Procedure / expected result | Evidence / individual test status |
|---|---|---|
| A | Compile and flash exact FINAL, check splash, stable boot and quiet serial | Not separately documented |
| B | LIB all categories; centered read-only slot, ±1/±10 short/hold, wrap 000/127; no overlap | Layout confirmed by user; individual gestures not separately documented |
| C | Check selected/loaded names and empty slots; load does not happen on browse | FIX2 name display confirmed |
| D | EXT play, change KIT/PATTERN/PERF/SONG and listen for transitions | FIX1/2 pattern/perf/song observed |
| E | Save to unused slots during EXT PLAY, reload after backup | Not separately documented |
| F | USB MIDI device name, DIN/USB real RX/TX, notes 53–66, CC table | Not separately documented |
| G | Separate DIN/USB CC32 and PC banks; live SONG PC | Not separately documented |
| H | External MIDI clock FA/F8/FC, live recall; no feedback loop | Not separately documented; FB unsupported |
| I | All pages, GRID/EDIT, ADV, learn map save/load at STOP, PANIC | Not separately documented |
| J | Quiet mode, SYS stats, diagnostic commands | Not separately documented |

## Optional targeted audit
Start an EXT song. Send `debug 1`, `audit start`, `debug 0`. Switch songs/kits and operate browser. Send `debug 1`, `audit stop`, `debug 0`. Collect AUDIT RESULT, COVERAGE, STACK and MEM. Aim for zero PRE deadline misses, I2S errors and queue drops. Budget 5804 µs. TOTAL/WRITE include I2S waiting and are not the PRE deadline measure. all_fx_playing counts nonzero FX settings, not measured wet signal. active_union counts end-of-block active voices. Audit window averages include idle. No audio dropout measurement or exhaustive timing guarantee. See `../validation/RC1_VALIDATION.md` for prior results. No compiled BIN or independently measured FINAL build. Overall RC1 approval is recorded.
