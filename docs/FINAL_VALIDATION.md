# RTAL POPS-14 V1.0.0 FINAL — validation record

On 2026-12-14 the user confirmed LIB BROWSER UI POLISH on hardware and explicitly approved V1.0.0 RC1 for FINAL. This is overall acceptance, not individual confirmation of every A–J test. The FINAL is a version-only source derivative of RC1. No fresh ESP32 target compile/flash or measured FINAL hardware audit was performed here. Actual USB device enumeration/RX/TX, external clock, live saves and live Song Program Change were not separately evidenced in the supplied logs. Public name clearance remains open. No compiled BIN or Firmware Manager package.

## New FINAL checks
28 source files byte-identical to RC1; MPApp.cpp and renamed INO differ only in version/release strings (reverse substitution verified). Seven freshly executed native scripts passed (exit 0): browser UI, MIDI dispatch, serial debug, live recall control, actual factory SD codec, touch, pattern UI. Logs in `final/`; test scripts point to the FINAL sketch. Original credits and licensing preserved. No new DSP stress benchmark.

## Prior hardware evidence
See historical `RC1_VALIDATION.md` and FIX1/FIX2 logs. Earlier measured 59,717 blocks / 346.661141 seconds, zero reported PRE misses, I2S errors and clips; internal clock only. The 136 SD preset records and eight internal kits passed the new native codec test. No new DSP or GUI logic.
