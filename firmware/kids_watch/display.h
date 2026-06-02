/**
 * @file display.h
 * @brief ST7789V display driver and LVGL integration
 *
 * Provides initialisation, backlight control, boot animation,
 * and the LVGL flush callback for the 1.69" 240x280 TFT panel.
 *
 * Library dependencies:
 *   - Arduino_GFX_Library (or TFT_eSPI configured for ST7789V)
 *   - lvgl v8.x
 */

#pragma once
#ifndef DISPLAY_H
#define DISPLAY_H

#include <Arduino.h>
#include <lvgl.h>
#include "config.h"

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

/**
 * @brief  Initialise the display hardware, LVGL, and the flush/tick callbacks.
 *         Must be called before any LVGL draw operation.
 */
void display_init();

/**
 * @brief  Set the LCD backlight brightness.
 * @param  brightness  0 (off) … 255 (full brightness)
 */
void display_set_backlight(uint8_t brightness);

/**
 * @brief  Blocking boot animation: logo fade-in, progress bar, version string.
 *         Runs for ~2 s before returning.
 */
void display_show_boot_animation();

/**
 * @brief  Called periodically from the main loop (or a timer) to drive
 *         the LVGL task handler.  Also increments the LVGL tick.
 */
void display_lv_task_handler();

/**
 * @brief  Return the underlying lv_disp_t pointer (used by ui.cpp).
 */
lv_disp_t* display_get_disp();

#endif // DISPLAY_H
