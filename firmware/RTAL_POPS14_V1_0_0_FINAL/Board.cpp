// SPDX-License-Identifier: GPL-3.0-only
// RealTimeAudioLab DRUMTRONIQUE — see CREDITS.md and LICENSE.
#include "Board.h"
#include "MPSerialDebug.h"
#include "PINS_JC4827W543.h"

#include <Arduino_GFX_Library.h>
#include <SPI.h>
#include <SD.h>
#include <TAMC_GT911.h>
#include <Wire.h>
#include "MPTouchInput.h"
#include "esp_heap_caps.h"
#include "esp_memory_utils.h"
#include <new>
#include <cstring>

static SPIClass sSdSPI(HSPI);

static Arduino_DataBus *sBus = nullptr;
static Arduino_GFX *sGfx = nullptr;
static Arduino_NV3041A *sPanel = nullptr;

static TAMC_GT911 sTouch(
    TOUCH_SDA, TOUCH_SCL,
    TOUCH_INT, TOUCH_RES,
    LCD_WIDTH, LCD_HEIGHT
);

// LVGL 8.4 display/input objects.  These driver structs must remain alive
// for the complete lifetime of LVGL, therefore they are static.
static lv_disp_draw_buf_t sDrawBufDesc;
static lv_disp_drv_t sDispDrv;
static lv_disp_t *sDisplay = nullptr;
static lv_indev_drv_t sIndevDrv;
static lv_indev_t *sIndev = nullptr;
static lv_color_t *sDrawBuf = nullptr;

static bool sSDReady = false;
// Owned exclusively by the setup/Core-0 LVGL thread (no audio access).
static MPTouch::Filter sTouchFilter;
// TAMC_GT911 remains responsible for the original reset/address/config setup.
// Only the runtime read path is replaced, with checked Wire transactions.
struct TouchBus {
    bool read(uint16_t reg,uint8_t *buf,size_t len) {
        Wire.beginTransmission(GT911_ADDR1);
        Wire.write(uint8_t(reg>>8));Wire.write(uint8_t(reg));
        if(Wire.endTransmission(false)!=0) return false;
        if(Wire.requestFrom(uint8_t(GT911_ADDR1),len)!=len){
            while(Wire.available()) Wire.read();
            return false;
        }
        for(size_t i=0;i<len;++i){int v=Wire.read();if(v<0)return false;buf[i]=uint8_t(v);}
        return true;
    }
    bool ack() {
        Wire.beginTransmission(GT911_ADDR1);
        Wire.write(uint8_t(0x81));Wire.write(uint8_t(0x4e));Wire.write(uint8_t(0));
        return Wire.endTransmission()==0;
    }
};
static TouchBus sTouchBus;
static constexpr uint32_t lvglIntervalMs = 5;
static volatile uint32_t sGuiFrames = 0;
static volatile uint32_t sGuiFlushes = 0;
static volatile uint64_t sGuiPixels = 0;

// Guition Arduino_GFX RGB565 bitmap flush; unchanged internal DMA buffer from FIX1.
static constexpr uint16_t LVGL_BUF_LINES = 16;
static constexpr size_t LVGL_BUF_PIXELS = LCD_WIDTH * LVGL_BUF_LINES;
static constexpr size_t LVGL_BUF_BYTES = LVGL_BUF_PIXELS * sizeof(lv_color_t);

static void flushCB(
    lv_disp_drv_t *disp,
    const lv_area_t *area,
    lv_color_t *color_p)
{
    const int32_t w = area->x2 - area->x1 + 1;
    const int32_t h = area->y2 - area->y1 + 1;
    const uint32_t pixels = (uint32_t)w * (uint32_t)h;
    sGuiFlushes++;
    sGuiPixels += pixels;
    // Guition JC4827W543 LvglWidgets reference flush path.
    // The Arduino_GFX driver handles the NV3041A address window and transfer.
#if defined(LV_COLOR_16_SWAP) && (LV_COLOR_16_SWAP != 0)
    sGfx->draw16bitBeRGBBitmap(area->x1, area->y1,
                               reinterpret_cast<uint16_t *>(&color_p->full),
                               (uint16_t)w, (uint16_t)h);
#else
    sGfx->draw16bitRGBBitmap(area->x1, area->y1,
                             reinterpret_cast<uint16_t *>(&color_p->full),
                             (uint16_t)w, (uint16_t)h);
#endif
    if(lv_disp_flush_is_last(disp)) sGuiFrames++;
    lv_disp_flush_ready(disp);
}

static void touchCB(
    lv_indev_drv_t *indev_drv,
    lv_indev_data_t *data)
{
    (void)indev_drv;
    const auto frame=MPTouch::readFrame(sTouchBus,LCD_WIDTH,LCD_HEIGHT);
    // A canceled gesture disarms the button gate before REL. Let LVGL
    // finish its normal release path so pressed styles do not get stuck.
    sTouchFilter.update(frame,millis());
    data->point.x=sTouchFilter.x;
    data->point.y=sTouchFilter.y;
    data->state=sTouchFilter.pressed?LV_INDEV_STATE_PR:LV_INDEV_STATE_REL;
    data->continue_reading=false;

}

bool Board::begin()
{
    pinMode(GFX_BL, OUTPUT);
    digitalWrite(GFX_BL, LOW);

    // -------------------------------------------------------------------------
    // 1. SD first - initialize SD before display
    // -------------------------------------------------------------------------
    
    pinMode(SD_CS, OUTPUT);
    digitalWrite(SD_CS, HIGH);
    delay(10);

    
    sSdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, -1);
    delay(20);

    
    sSDReady = SD.begin(SD_CS, sSdSPI, SD_SPEED);

    if (sSDReady) {
        const uint8_t cardType = SD.cardType();
        const uint64_t cardSizeMB = SD.cardSize() / (1024ULL * 1024ULL);
        
    } else {
        
    }

    // -------------------------------------------------------------------------
    // 2. QSPI / NV3041A after SD
    // -------------------------------------------------------------------------
    
    sBus = new(std::nothrow) Arduino_ESP32QSPI(GFX_CS, GFX_SCK, GFX_D0, GFX_D1, GFX_D2, GFX_D3);
    if (!sBus) {
        
        return false;
    }
    

    
    sPanel = new(std::nothrow) Arduino_NV3041A(sBus, GFX_NOT_DEFINED, 0, true);
    sGfx = sPanel;
    if (!sPanel) {
        
        return false;
    }
    

    // Controlled LCD reset BEFORE NV3041A initialization.
    // External 220-ohm series resistor from GPIO5 to LCD RESET required.
    // Open-drain never actively drives the RC reset node HIGH.
#if RTAL_LCD_HW_RESET_ENABLE
    
    digitalWrite(RTAL_LCD_RESET_GPIO, LOW);
    pinMode(RTAL_LCD_RESET_GPIO, OUTPUT_OPEN_DRAIN);
    delay(RTAL_LCD_RESET_LOW_MS);
    digitalWrite(RTAL_LCD_RESET_GPIO, HIGH); // Open-drain HIGH = release
    delay(RTAL_LCD_RESET_RELEASE_MS);
    
#else
    
#endif

    
    if (!sGfx->begin(GFX_SPEED)) {
        
        return false;
    }
    
    
    // no diagnostic RGB bars, no 1.5 second boot delay.
    sGfx->fillScreen(RGB565_BLACK);

    // The setup task draws the flash splash after the board is initialized.
    digitalWrite(GFX_BL, HIGH);

    // -------------------------------------------------------------------------
    // 3. LVGL 8.4.0
    // -------------------------------------------------------------------------
    
    lv_init();
    // Test the actual linked LVGL allocator, not only the sketch header macros.
    void *probe=lv_mem_alloc(64);
    if(!probe){MP_DEBUG_PRINTLN("LVGL allocator probe FAILED");return false;}
    const bool lvExternal=esp_ptr_external_ram(probe);
    lv_mem_free(probe);
    MP_DEBUG_PRINTF("LVGL heap | probe=%s | recommended=PSRAM (see lv_conf.h)\n",lvExternal?"PSRAM":"NOT_PSRAM");
    if(!lvExternal){MP_DEBUG_PRINTLN("LVGL CONFIG REQUIRED | activate supplied lv_conf.h in LVGL library; clean rebuild");return false;}

    
    sDrawBuf = static_cast<lv_color_t *>(
        heap_caps_malloc(LVGL_BUF_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT)
    );
    if (!sDrawBuf) {
        MP_DEBUG_PRINTLN("LVGL draw buffer DMA allocation FAILED");
        return false;
    }
    MP_DEBUG_PRINTF("LVGL draw buffer | internal DMA=%u bytes lines=%u\n",unsigned(LVGL_BUF_BYTES),unsigned(LVGL_BUF_LINES));
    
    

    lv_disp_draw_buf_init(&sDrawBufDesc, sDrawBuf, nullptr, LVGL_BUF_PIXELS);

    
    lv_disp_drv_init(&sDispDrv);
    sDispDrv.hor_res = LCD_WIDTH;
    sDispDrv.ver_res = LCD_HEIGHT;
    sDispDrv.flush_cb = flushCB;
    sDispDrv.draw_buf = &sDrawBufDesc;
    sDisplay = lv_disp_drv_register(&sDispDrv);
    if (!sDisplay) {
        
        return false;
    }
    // LVGL input remains responsive, but full display refresh is
    // limited to 25 Hz to reduce shared flash/cache/QSPI pressure on Core1.
    // LVGL 8.4 display owns its internal refresh timer.
    if (sDisplay->refr_timer) lv_timer_set_period(sDisplay->refr_timer, 40);
    

    // -------------------------------------------------------------------------
    // 4. GT911 + LVGL 8.4 input driver
    // -------------------------------------------------------------------------
    
    sTouch.begin(GT911_ADDR1);
    sTouch.setRotation(ROTATION_INVERTED);
    MP_DEBUG_PRINTF("TOUCH | GT911 ready-frame reader | release_ms=%u | single pointer\n",unsigned(MPTouch::Filter::releaseMs));

    
    lv_indev_drv_init(&sIndevDrv);
    sIndevDrv.type = LV_INDEV_TYPE_POINTER;
    sIndevDrv.read_cb = touchCB;
    sIndev = lv_indev_drv_register(&sIndevDrv);
    if (!sIndev) {
        
        return false;
    }
    

    digitalWrite(GFX_BL, HIGH);
    
    return true;
}


bool Board::showSplashRGB565(const uint16_t *pixels, uint16_t width, uint16_t height)
{
    if (!sGfx || !pixels) return false;
    if (width != LCD_WIDTH || height != LCD_HEIGHT) return false;
    // Reuse the already allocated internal DMA draw buffer before LVGL runs.
    // Flash pixels are native RGB565 words; no LVGL byte-swap applies here.
    static_assert(sizeof(lv_color_t)==sizeof(uint16_t), "RGB565 required");
    if (!sDrawBuf) return false;
    for (uint16_t y=0;y<height;y+=LVGL_BUF_LINES) {
        const uint16_t lines=(height-y<LVGL_BUF_LINES)?height-y:LVGL_BUF_LINES;
        memcpy(sDrawBuf,pixels+size_t(y)*width,size_t(lines)*width*sizeof(uint16_t));
        sGfx->draw16bitRGBBitmap(0,y,reinterpret_cast<uint16_t *>(sDrawBuf),width,lines);
    }
    return true;
}


void Board::serviceLVGL()
{
    // LVGL 8.x uses an explicit tick increment.
    // Feed the LVGL tick from Arduino millis() on every service call, even if
    // the expensive timer handler itself is throttled to 5 ms.
    static uint32_t lastTickMs = 0;
    static uint32_t lastHandlerMs = 0;
    const uint32_t now = millis();

    if(lastTickMs == 0) lastTickMs = now;
    const uint32_t elapsed = (uint32_t)(now - lastTickMs);
    if(elapsed) {
        lv_tick_inc(elapsed);
        lastTickMs = now;
    }

    if((uint32_t)(now - lastHandlerMs) < lvglIntervalMs)
        return;
    lastHandlerMs = now;

    lv_timer_handler();
}

bool Board::retrySD(uint32_t speedHz) {
    // Only called on the Core0 GUI/setup thread while no SD File is open.
    // Do not touch QSPI, LVGL, GT911, I2S or MIDI.
    
    SD.end();
    sSDReady=false;
    sSdSPI.end();
    pinMode(SD_CS,OUTPUT);
    digitalWrite(SD_CS,HIGH);
    delay(80);
    sSdSPI.begin(SD_SCK,SD_MISO,SD_MOSI,-1);
    delay(40);
    sSDReady=SD.begin(SD_CS,sSdSPI,speedHz);
    if(sSDReady && SD.cardType()!=CARD_NONE) {
        return true; // Mount and preset data are deliberately reported separately.
    }
    sSDReady=false;
    
    return false;
}
bool Board::sdReady() { return sSDReady; }
bool Board::touchPressed() { return sTouchFilter.pressed; }
bool Board::touchHeldForRepeat(){return sTouchFilter.pressed && sTouchFilter.rawPressed && !sTouchFilter.pending && !sTouchFilter.quarantine;}
bool Board::touchPosition(int16_t &x,int16_t &y) {
    if(!sTouchFilter.pressed)return false;
    x=sTouchFilter.x;y=sTouchFilter.y;return true;
}
uint32_t Board::touchLastChangeMs() { return sTouchFilter.lastChange; }

void Board::suppressTouchUntilReleased(uint32_t settleMs) {
    if(settleMs<30)settleMs=30;
    if(settleMs>300)settleMs=300;
    sTouchFilter.suppress(millis(),settleMs);
}
bool Board::acceptTouchAction(){return sTouchFilter.acceptAction();}
void Board::resetTouchStats(){sTouchFilter.resetStats();}
void Board::reportTouchStats(){
    const auto &s=sTouchFilter.stats;
    MP_DEBUG_PRINTF("TOUCH | polls=%lu empty=%lu raw_down=%lu raw_up=%lu faults=%lu multi=%lu press=%lu release=%lu merged=%lu cancel=%lu actions=%lu blocked=%lu held=%u pending=%u quarantine=%u raw_held=%u\n",
        (unsigned long)s.polls,(unsigned long)s.empty,(unsigned long)s.rawDown,(unsigned long)s.rawUp,
        (unsigned long)s.faults,(unsigned long)s.multiple,(unsigned long)s.presses,(unsigned long)s.releases,
        (unsigned long)s.merged,(unsigned long)s.cancels,(unsigned long)s.actions,(unsigned long)s.blocked,
        unsigned(sTouchFilter.pressed),unsigned(sTouchFilter.pending),unsigned(sTouchFilter.quarantine),unsigned(sTouchFilter.rawPressed));
}

uint32_t Board::guiFrameCount() { return sGuiFrames; }
uint32_t Board::guiFlushCount() { return sGuiFlushes; }
uint64_t Board::guiPixelCount() { return sGuiPixels; }

