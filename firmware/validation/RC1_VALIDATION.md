# RTAL POPS-14 V1.0.0 RC1 — validation record

Date: 2026-12-14. Base: V0.9B FIX3 LIB BROWSER UI POLISH. Exact input SHA256 `44a45e18c1c05b8ac9e9137cc1ee591d9ef898fcf70d5dbf8174eaec8b9ac86c`.

## New RC1 checks
28 unchanged .c/.cpp/.h/.ino source files; two version-only changes (MPApp.cpp and renamed INO), verified by reversing the version strings and comparing bytes. All original license and credit files preserved byte-for-byte. The existing diagnostic policy `RTAL_SERIAL_DEBUG=0` is retained. No DSP or GUI logic changed, no new benchmark run.

Seven native test scripts completed with exit 0. Logs are in `rc1/`:
- `run_lib_browser_ui.sh`: 2048 navigation cases, 16 hold/release cases, geometry, non-interactive slot, optimized and UBSan.
- `run_midi_dispatch.sh`: current 53–66 map, fixed CCs, transport and learn conflict behavior (host stubs).
- `run_serial_debug.sh`: default off, toggles, argument suppression.
- `run_live_performance_control.sh`: extracted command path, asynchronous library, live performance and song, names, GUI/PC, busy and save protection.
- `run_audit_sd.sh`: all 136 actual factory SD records loaded via MPStore, decoded/validated/prepared/re-encoded byte-identically; 8 internal kits.
- `run_touch.sh`: state-machine model and simulated gestures.
- `run_pattern_ui.sh`: GRID/EDIT model and geometry.

Native tests are not full ESP32 builds or physical IO. Some inherited test output labels identify historical version names intentionally. Existing source fixtures and scripts included; historical FIX2/FIX3 logs in `prior/`, including FIX2 incomplete combined host suite. No fresh full DSP stress benchmark. Use `sh run_audit_sd.sh /absolute/path/to/RTAL_POPS14_FACTORY_LIBRARY.zip` for actual factory media verification.

## Hardware evidence (earlier builds only)
Exact supplied logs `FIX1_hardware.txt`, `FIX2_hardware.txt`. RC1 is not the measured binary. User reported SMART LIBRARY BROWSER works and requested layout improvement; FIX3 physical acceptance not explicitly confirmed.

| Metric | FIX1 | FIX2 |
|---|---:|---:|
| Blocks | 44326 | 15391 |
| Elapsed µs | 257316125 | 89345016 |
| PRE average / peak µs | 1556 / 4112 | 1335 / 3593 |
| DSP average / peak µs | 1488 / 4004 | 1274 / 3505 |
| Budget µs | 5804 | 5804 |
| Misses / driver errors / short writes / clips / drops / MIDI TX drops | all 0 | all 0 |
| EXT playing blocks | 30829 | 12773 |
| All-FX playing blocks | 10318 | 678 |
| KIT / PATTERN / PERF / SONG applied | 0 / 4 / 6 / 0 | 0 / 0 / 0 / 6 |
| Library I/O / errors | 11 / 0 | 7 / 0 |
| Name queries / errors | n/a | 2 / 0 |
| Internal free / PSRAM free bytes | 146260 / 7999544 | 146096 / 7985900 |

Both internal-clock tests, representative workloads only, averages include stopped sections; no claim of measured speedup. TOTAL peak includes I2S wait (5860 / 5850 µs). Combined 59717 blocks over 346.661141 seconds, zero reported PRE misses. No guarantee of absence of audible transitions or unmeasured underruns. 14 active voice bits in FIX1, 13 in FIX2.

## RC1 release gates
Target compile/flash, FIX3 browser layout on real display, actual MIDI device name and RX/TX, live saves and external-clock live recall require separate confirmation. Public trademark clearance open. No compiled BIN or flash-manager image. See SYSTEM_AUDIT.md in sketch folder. Do not mark as FINAL before user acceptance.

## Subsequent release decision (2026-12-14)
On 2026-12-14 the user confirmed LIB BROWSER UI POLISH on hardware and explicitly approved V1.0.0 RC1 for FINAL. This is overall acceptance, not individual confirmation of every A–J test. The FINAL is a version-only source derivative of RC1. No fresh ESP32 target compile/flash or measured FINAL hardware audit was performed here. Actual USB device enumeration/RX/TX, external clock, live saves and live Song Program Change were not separately evidenced in the supplied logs. Public name clearance remains open. No compiled BIN or Firmware Manager package. See FINAL_VALIDATION.md.
