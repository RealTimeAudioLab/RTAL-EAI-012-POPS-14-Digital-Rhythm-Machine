#ifndef LV_CONF_H
#define LV_CONF_H

/* RTAL MINI POPS FIX1
 *
 * ESP32-S3 stability configuration:
 * - LVGL is serviced from the Core-0 GUI task via lv_timer_handler().
 * - No LVGL OS worker threads are required.
 * - One software draw unit prevents creation of parallel swdraw workers.
 */

#define LV_COLOR_DEPTH 16

/* UI timing, 16 ms parameter redraw coalescing */
#define LV_DISP_DEF_REFR_PERIOD 16
#define LV_INDEV_DEF_READ_PERIOD 5

/* LVGL 8.4 object/style/text/draw scratch allocator: explicit PSRAM.
 * This does NOT allocate the display DMA buffer; Board.cpp owns that buffer.
 * Activate this file in the actual LVGL library configuration and rebuild it.
 * PSRAM is required for FIX1. Do not silently exhaust internal DMA SRAM.
 */
#define LV_MEM_CUSTOM 1
#define LV_MEM_CUSTOM_INCLUDE "esp_heap_caps.h"
#define LV_MEM_CUSTOM_ALLOC(n) heap_caps_malloc((n), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
#define LV_MEM_CUSTOM_FREE(p) heap_caps_free(p)
#define LV_MEM_CUSTOM_REALLOC(p,n) heap_caps_realloc((p), (n), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)




#define LV_USE_LOG 0

#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1

#endif
