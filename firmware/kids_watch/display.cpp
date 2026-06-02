/**
 * @file display.cpp
 * @brief ST7789V display driver and LVGL integration – implementation
 *
 * Uses the Arduino_GFX_Library for low-level SPI communication with the
 * ST7789V panel and hooks LVGL's flush/tick callbacks into it.
 *
 * Required libraries:
 *   - moononournation/Arduino_GFX_Library  ≥1.3.7
 *   - lvgl/lvgl                            ≥8.3.0
 */

#include "display.h"

#include <Arduino_GFX_Library.h>
#include <lvgl.h>

#include "config.h"

// =============================================================================
// Private: Arduino_GFX objects
// =============================================================================

// SPI data bus – software CS/DC/RST for full control
static Arduino_DataBus* s_bus = nullptr;
static Arduino_GFX*     s_gfx = nullptr;

// =============================================================================
// Private: LVGL draw buffer
// =============================================================================
// Two buffers for double-buffering (reduces tearing)
static lv_disp_draw_buf_t s_draw_buf;
static lv_color_t         s_buf1[DISPLAY_WIDTH * LVGL_BUF_LINES];
static lv_color_t         s_buf2[DISPLAY_WIDTH * LVGL_BUF_LINES];

// LVGL display driver struct
static lv_disp_drv_t s_disp_drv;
static lv_disp_t*    s_disp = nullptr;

// =============================================================================
// Private: LVGL flush callback
// =============================================================================
/**
 * LVGL calls this whenever a region of the frame buffer is ready to be pushed
 * to the physical display.  We forward the pixel data to Arduino_GFX.
 */
static void lvgl_flush_cb(lv_disp_drv_t* drv, const lv_area_t* area, lv_color_t* color_p)
{
    uint32_t w = (area->x2 - area->x1 + 1);
    uint32_t h = (area->y2 - area->y1 + 1);

    s_gfx->draw16bitRGBBitmap(
        area->x1, area->y1,
        (uint16_t*)color_p,
        w, h
    );

    lv_disp_flush_ready(drv);  // Signal LVGL that flush is complete
}

// =============================================================================
// Private: LVGL tick callback (called from display_lv_task_handler)
// =============================================================================
static void lvgl_tick_inc_cb()
{
    lv_tick_inc(LVGL_TICK_PERIOD_MS);
}

// =============================================================================
// display_init()
// =============================================================================
void display_init()
{
    LOG("display_init(): configuring SPI bus …");

    // --- Arduino_GFX data bus (hardware SPI + software CS/DC) ---------------
    s_bus = new Arduino_HWSPI(
        PIN_LCD_DC,  // DC / RS
        PIN_LCD_CS,  // CS
        PIN_SPI_SCLK,
        PIN_SPI_MOSI,
        -1           // MISO – not used
    );

    // --- ST7789V panel (240 × 280, no RST pin connected) --------------------
    s_gfx = new Arduino_ST7789(
        s_bus,
        PIN_LCD_RST,          // RST (−1 if wired to EN)
        DISPLAY_ROTATION,
        true,                  // IPS panel? set true for most 1.69" modules
        DISPLAY_WIDTH,
        DISPLAY_HEIGHT,
        0, 0,                  // col/row offsets (0 for 240×280)
        DISPLAY_WIDTH,
        DISPLAY_HEIGHT
    );

    bool ok = s_gfx->begin(SPI_FREQ_HZ);
    if (!ok) {
        LOGE("display_init(): Arduino_GFX begin() FAILED");
        // Continue anyway – UI will be blank but firmware won't crash
    }

    s_gfx->fillScreen(BLACK);  // Clear to black immediately
    LOG("display_init(): panel initialised (%dx%d)", DISPLAY_WIDTH, DISPLAY_HEIGHT);

    // --- Backlight PWM -------------------------------------------------------
    ledcSetup(DISPLAY_BL_CHANNEL, DISPLAY_BL_FREQ, DISPLAY_BL_RES);
    ledcAttachPin(PIN_LCD_BL, DISPLAY_BL_CHANNEL);
    display_set_backlight(0);  // Off during LVGL init

    // --- LVGL ----------------------------------------------------------------
    lv_init();

    lv_disp_draw_buf_init(
        &s_draw_buf,
        s_buf1,
        s_buf2,
        DISPLAY_WIDTH * LVGL_BUF_LINES
    );

    lv_disp_drv_init(&s_disp_drv);
    s_disp_drv.hor_res  = DISPLAY_WIDTH;
    s_disp_drv.ver_res  = DISPLAY_HEIGHT;
    s_disp_drv.flush_cb = lvgl_flush_cb;
    s_disp_drv.draw_buf = &s_draw_buf;
    s_disp_drv.full_refresh = 0;  // Partial refresh enabled

    s_disp = lv_disp_drv_register(&s_disp_drv);

    LOG("display_init(): LVGL initialised");
}

// =============================================================================
// display_set_backlight()
// =============================================================================
void display_set_backlight(uint8_t brightness)
{
    ledcWrite(DISPLAY_BL_CHANNEL, brightness);
}

// =============================================================================
// display_show_boot_animation()
// =============================================================================
/**
 * Draws a simple but visually appealing boot animation directly onto the
 * Arduino_GFX canvas (before LVGL UI is shown):
 *   1. Gradual backlight fade-in
 *   2. Cyan pulsing circle (logo placeholder)
 *   3. "KidsWatch" text
 *   4. Animated progress bar
 *   5. Firmware version
 */
void display_show_boot_animation()
{
    // Colour constants
    const uint16_t BG    = 0x080C;  // ~#0D1117 in RGB565
    const uint16_t CYAN  = s_gfx->color565(0, 229, 255);  // #00E5FF
    const uint16_t WHITE = s_gfx->color565(230, 237, 243);
    const uint16_t DIM   = s_gfx->color565(139, 148, 158);

    s_gfx->fillScreen(BG);

    int cx = DISPLAY_WIDTH  / 2;
    int cy = DISPLAY_HEIGHT / 2 - 30;

    // --- Fade backlight in ---------------------------------------------------
    for (int b = 0; b <= DISPLAY_BL_DEFAULT; b += 4) {
        display_set_backlight(b);
        delay(6);
    }

    // --- Animated logo circles (pulse effect) --------------------------------
    for (int pass = 0; pass < 3; pass++) {
        for (int r = 20; r <= 50; r += 2) {
            s_gfx->fillCircle(cx, cy, r,     BG);   // erase previous
            s_gfx->drawCircle(cx, cy, r,     CYAN);
            s_gfx->drawCircle(cx, cy, r - 1, CYAN);
            s_gfx->fillCircle(cx, cy, 18,    CYAN); // solid inner
            delay(12);
        }
        for (int r = 50; r >= 20; r -= 2) {
            s_gfx->fillCircle(cx, cy, r,     BG);
            s_gfx->drawCircle(cx, cy, r,     CYAN);
            s_gfx->drawCircle(cx, cy, r - 1, CYAN);
            s_gfx->fillCircle(cx, cy, 18,    CYAN);
            delay(12);
        }
    }

    // --- "KidsWatch" text ----------------------------------------------------
    s_gfx->fillScreen(BG);
    s_gfx->fillCircle(cx, cy, 40, CYAN);

    // Inner star / asterisk symbol using lines
    for (int a = 0; a < 360; a += 45) {
        float rad = a * PI / 180.0f;
        int x1 = cx + (int)(10 * cos(rad));
        int y1 = cy + (int)(10 * sin(rad));
        int x2 = cx + (int)(28 * cos(rad));
        int y2 = cy + (int)(28 * sin(rad));
        s_gfx->drawLine(x1, y1, x2, y2, BG);
    }

    s_gfx->setTextColor(WHITE);
    s_gfx->setTextSize(2);
    // Centre "KidsWatch"
    int16_t tw = 9 * 2 * 6;  // approx char width
    s_gfx->setCursor(cx - tw / 2, cy + 60);
    s_gfx->print("KidsWatch");

    s_gfx->setTextColor(DIM);
    s_gfx->setTextSize(1);
    s_gfx->setCursor(cx - 20, cy + 82);
    s_gfx->print("v" FW_VERSION_STR);

    delay(300);

    // --- Progress bar --------------------------------------------------------
    int barX  = 20;
    int barY  = DISPLAY_HEIGHT - 35;
    int barW  = DISPLAY_WIDTH - 40;
    int barH  = 6;
    s_gfx->drawRect(barX, barY, barW, barH, DIM);

    for (int p = 0; p <= barW - 2; p += 2) {
        s_gfx->fillRect(barX + 1, barY + 1, p, barH - 2, CYAN);
        delay(10);
    }

    delay(300);

    // Fade out to hand over to LVGL
    for (int b = DISPLAY_BL_DEFAULT; b >= 0; b -= 8) {
        display_set_backlight(b);
        delay(8);
    }

    s_gfx->fillScreen(BG);
    display_set_backlight(DISPLAY_BL_DEFAULT);

    LOG("display_show_boot_animation(): done");
}

// =============================================================================
// display_lv_task_handler()
// =============================================================================
void display_lv_task_handler()
{
    lvgl_tick_inc_cb();
    lv_task_handler();
}

// =============================================================================
// display_get_disp()
// =============================================================================
lv_disp_t* display_get_disp()
{
    return s_disp;
}
