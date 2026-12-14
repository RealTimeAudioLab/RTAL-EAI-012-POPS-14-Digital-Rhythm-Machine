// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Default quiet at every boot. Set to 1 for boot diagnostics on a debug build.
#ifndef RTAL_SERIAL_DEBUG
#define RTAL_SERIAL_DEBUG 0
#endif
extern bool rtalSerialDebug;
// Guard before argument evaluation. No formatting or Serial TX when disabled.
// Setup and Core 0 control own this flag; audio and library worker never log here.
#define MP_DEBUG_PRINTF(...) do { if (rtalSerialDebug) { Serial.printf(__VA_ARGS__); } } while (0)
#define MP_DEBUG_PRINTLN(...) do { if (rtalSerialDebug) { Serial.println(__VA_ARGS__); } } while (0)
