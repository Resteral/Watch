/**
 * @file config.h
 * @brief Central configuration for Kids AI Smartwatch (ESP32-S3)
 *
 * Contains all pin definitions, peripheral addresses, WiFi credentials,
 * display settings, and LVGL configuration constants.
 *
 * Hardware:
 *   - MCU:      ESP32-S3
 *   - Display:  1.69" ST7789V TFT 240x280 (SPI)
 *   - Touch:    CST816S capacitive (I2C 0x15)
 *   - IMU:      MPU-6050 6-axis (I2C 0x68)
 *   - HR:       MAX30102 pulse-ox (I2C 0x57)
 *   - Audio:    MAX98357A amp + INMP441 mic (I2S)
 *   - Wireless: Built-in ESP32-S3 WiFi + BLE
 */

#pragma once
#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// =============================================================================
// FIRMWARE VERSION
// =============================================================================
#define FW_VERSION_MAJOR    1
#define FW_VERSION_MINOR    0
#define FW_VERSION_PATCH    0
#define FW_VERSION_STR      "1.0.0"
#define DEVICE_NAME         "KidsWatch"
#define DEVICE_MODEL        "KW-S3-001"

// =============================================================================
// SPI PINS  (Display ST7789V)
// =============================================================================
#define PIN_SPI_MOSI        35
#define PIN_SPI_MISO        -1   // Not used (display write-only)
#define PIN_SPI_SCLK        36
#define PIN_LCD_CS          34
#define PIN_LCD_DC          37
#define PIN_LCD_BL          4    // Backlight (PWM)
#define PIN_LCD_RST         -1   // Tied to ESP32 EN or always high

// SPI speed (ST7789V supports up to 80 MHz; use 40 MHz for stability)
#define SPI_FREQ_HZ         40000000UL

// =============================================================================
// DISPLAY SETTINGS
// =============================================================================
#define DISPLAY_WIDTH       240
#define DISPLAY_HEIGHT      280
#define DISPLAY_ROTATION    0    // 0=portrait, 1=landscape, 2=portrait-inverted, 3=landscape-inverted
#define DISPLAY_BL_CHANNEL  0    // LEDC channel for backlight PWM
#define DISPLAY_BL_FREQ     5000 // Backlight PWM frequency (Hz)
#define DISPLAY_BL_RES      8    // Backlight PWM resolution (bits)
#define DISPLAY_BL_DEFAULT  200  // Default brightness (0-255)

// =============================================================================
// I2C PINS  (Touch, IMU, HR Sensor)
// =============================================================================
#define PIN_I2C_SDA         21
#define PIN_I2C_SCL         22
#define I2C_FREQ_HZ         400000  // 400 kHz fast mode

// =============================================================================
// I2C DEVICE ADDRESSES
// =============================================================================
#define I2C_ADDR_TOUCH      0x15   // CST816S capacitive touch controller
#define I2C_ADDR_IMU        0x68   // MPU-6050 (AD0 = GND)
#define I2C_ADDR_HR         0x57   // MAX30102 pulse-oximeter

// =============================================================================
// TOUCH CONTROLLER (CST816S)
// =============================================================================
#define PIN_TOUCH_INT       5    // Touch interrupt (active LOW)
#define PIN_TOUCH_RST       6    // Touch reset (active LOW)
#define TOUCH_POLL_MS       20   // Touch polling interval when interrupt-less

// =============================================================================
// IMU (MPU-6050)
// =============================================================================
#define IMU_SAMPLE_RATE_HZ  50   // Sample rate for step counting
#define IMU_ACCEL_FS        2    // ±2g full-scale
#define IMU_GYRO_FS         250  // ±250°/s full-scale

// Step counting thresholds
#define STEP_THRESHOLD      1.2f // g-force delta threshold for step detection
#define STEP_DEBOUNCE_MS    300  // Minimum ms between valid steps

// =============================================================================
// HEART RATE SENSOR (MAX30102)
// =============================================================================
#define PIN_HR_INT          7    // MAX30102 interrupt pin
#define HR_SAMPLE_RATE      100  // Samples per second
#define HR_LED_POWER        0x1F // ~6.4 mA LED power
#define HR_FIFO_AVG         4    // FIFO sample averaging
#define HR_BUFFER_LEN       100  // SparkFun algorithm buffer length

// =============================================================================
// I2S AUDIO - SPEAKER (MAX98357A)
// =============================================================================
#define PIN_I2S_TX_LRCLK    15   // Word Select / Left-Right Clock
#define PIN_I2S_TX_BCLK     16   // Bit Clock
#define PIN_I2S_TX_DOUT     17   // Data Out (to amplifier)
#define I2S_TX_PORT         I2S_NUM_0
#define I2S_SAMPLE_RATE     16000
#define I2S_BITS_PER_SAMPLE 16
#define I2S_CHANNELS        1    // Mono
#define I2S_TX_BUF_LEN      512

// =============================================================================
// I2S AUDIO - MICROPHONE (INMP441)
// =============================================================================
#define PIN_I2S_RX_WS       15   // Word Select (shared with TX in half-duplex)
#define PIN_I2S_RX_SCK      16   // Serial Clock (shared with TX BCLK)
#define PIN_I2S_RX_SD       18   // Serial Data In (from microphone)
#define I2S_RX_PORT         I2S_NUM_1
#define I2S_RX_BUF_LEN      512
#define AUDIO_RECORD_MS     3000 // Max recording duration for voice command

// Wake word energy threshold (simple energy-based VAD)
#define WAKE_ENERGY_THRESHOLD  500000UL
#define WAKE_WINDOW_MS         1500   // Analysis window for wake word

// =============================================================================
// BUTTONS
// =============================================================================
#define PIN_BTN1            38   // SW1 – Power / Home (active LOW)
#define PIN_BTN2            39   // SW2 – Back / Function (active LOW)
#define BTN_DEBOUNCE_MS     50   // Debounce delay
#define BTN_LONG_PRESS_MS   800  // Long-press threshold

// =============================================================================
// VIBRATION MOTOR
// =============================================================================
#define PIN_VIBE            8    // Vibration motor (active HIGH via transistor)
#define VIBE_SHORT_MS       80   // Short pulse duration
#define VIBE_LONG_MS        300  // Long pulse duration

// =============================================================================
// RGB LED (Built-in NeoPixel on ESP32-S3 DevKit)
// =============================================================================
#define PIN_RGB_LED         48   // WS2812B NeoPixel data pin
#define NUM_RGB_LEDS        1    // Number of LEDs

// =============================================================================
// WIFI CREDENTIALS (Replace with actual values or use provisioning)
// =============================================================================
#define WIFI_SSID           "YOUR_WIFI_SSID"
#define WIFI_PASSWORD       "YOUR_WIFI_PASSWORD"
#define WIFI_CONNECT_TIMEOUT_MS  15000  // 15 seconds
#define WIFI_RECONNECT_INTERVAL_MS  30000  // Retry every 30 s

// =============================================================================
// COMPANION APP / PARENT PORTAL
// =============================================================================
#define PARENT_API_HOST     "192.168.5.149:3000"
#define PARENT_API_PORT     443
#define PARENT_API_KEY      "YOUR_API_KEY"
#define PARENT_REPORT_URL   "/api/v1/watch/report"
#define PARENT_CMD_URL      "/api/v1/watch/commands"
#define PARENT_REPORT_INTERVAL_S  300  // Send data every 5 minutes

// =============================================================================
// NTP TIME SYNC
// =============================================================================
#define NTP_SERVER1         "pool.ntp.org"
#define NTP_SERVER2         "time.nist.gov"
#define NTP_UTC_OFFSET_S    -18000  // UTC-5 (Eastern Standard Time); adjust!
#define NTP_DAYLIGHT_S      3600    // DST offset

// =============================================================================
// OTA UPDATE
// =============================================================================
#define OTA_HOSTNAME        DEVICE_NAME
#define OTA_PASSWORD        "watchota2024"
#define OTA_PORT            3232

// =============================================================================
// LVGL CONFIGURATION
// =============================================================================
// LVGL v8 – display driver buffer sizes
#define LVGL_BUF_LINES      40   // Number of display lines in each draw buffer
// Calculated buffer size:  DISPLAY_WIDTH * LVGL_BUF_LINES * 2 bytes (RGB565)
#define LVGL_TICK_PERIOD_MS 5    // LVGL tick increment period

// =============================================================================
// UI / THEME COLORS (hex → use lv_color_hex() in code)
// =============================================================================
#define UI_BG_COLOR         0x0D1117  // Dark background
#define UI_ACCENT_COLOR     0x00E5FF  // Cyan accent
#define UI_SURFACE_COLOR    0x161B22  // Card/surface background
#define UI_TEXT_PRIMARY     0xE6EDF3  // Primary text
#define UI_TEXT_SECONDARY   0x8B949E  // Secondary/dim text
#define UI_SUCCESS_COLOR    0x3FB950  // Green – healthy readings
#define UI_WARNING_COLOR    0xF78166  // Orange-red – warnings

// =============================================================================
// SENSOR UPDATE INTERVAL
// =============================================================================
#define SENSOR_UPDATE_MS    1000  // Sensor polling period (1 second)
#define STEPS_RESET_HOUR    0     // Reset step count at midnight (hour 0)

// =============================================================================
// BATTERY MONITORING
// =============================================================================
// Use ADC on a voltage divider (R1=100k, R2=100k) → VBAT/2 → ADC
// ESP32-S3 ADC1 channels; pick one not used by other pins
#define PIN_BATTERY_ADC     A0   // Analog pin for battery voltage divider
#define BATTERY_ADC_SAMPLES 16   // Average multiple readings
#define BATTERY_FULL_MV     4200 // mV at 100%
#define BATTERY_EMPTY_MV    3400 // mV at 0%
#define BATTERY_DIVIDER     2.0f // Voltage divider ratio (VBAT/2)

// =============================================================================
// DEBUG / LOGGING
// =============================================================================
#define SERIAL_BAUD         115200
#define DEBUG_ENABLED       1

#if DEBUG_ENABLED
  #define LOG(fmt, ...)  Serial.printf("[%s] " fmt "\n", __FUNCTION__, ##__VA_ARGS__)
  #define LOGE(fmt, ...) Serial.printf("[ERR][%s] " fmt "\n", __FUNCTION__, ##__VA_ARGS__)
#else
  #define LOG(fmt, ...)
  #define LOGE(fmt, ...)
#endif

#endif // CONFIG_H
