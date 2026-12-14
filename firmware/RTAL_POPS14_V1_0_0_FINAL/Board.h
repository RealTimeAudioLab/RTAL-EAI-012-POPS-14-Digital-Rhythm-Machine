// SPDX-License-Identifier: GPL-3.0-only
// RealTimeAudioLab DRUMTRONIQUE — see CREDITS.md and LICENSE.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

namespace Board {
    bool begin();
    bool showSplashRGB565(const uint16_t *pixels, uint16_t width, uint16_t height);
    void serviceLVGL();
    bool sdReady();
    bool retrySD(uint32_t speedHz);
    bool touchPressed();
    bool touchHeldForRepeat(); // valid physical contact, not a pending release
    bool touchPosition(int16_t &x,int16_t &y); // filtered LVGL pointer
    uint32_t touchLastChangeMs();
    // Quarantine touch after a GUI pause until released and stable.
    // Disarm the current gesture before LVGL processes its release.
    void suppressTouchUntilReleased(uint32_t settleMs = 90);
    bool acceptTouchAction(); // one discrete action per accepted gesture
    void resetTouchStats();
    void reportTouchStats();
    uint32_t guiFrameCount();
    uint32_t guiFlushCount();
    uint64_t guiPixelCount();
}

