/**
 * @file sensors.h
 * @brief IMU (MPU-6050) and HR/SpO2 (MAX30102) sensor interface
 *
 * Provides:
 *   - Step counting via MPU-6050 accelerometer (interrupt-driven)
 *   - Tilt / shake detection
 *   - Heart rate and SpO2 via MAX30102 + SparkFun algorithm
 *   - Battery voltage measurement
 *   - Centralised WatchSensorData struct
 */

#pragma once
#ifndef SENSORS_H
#define SENSORS_H

#include <Arduino.h>
#include "config.h"

// =============================================================================
// Data Structures
// =============================================================================

/**
 * @brief Aggregated sensor snapshot updated every SENSOR_UPDATE_MS.
 */
struct WatchSensorData {
    // --- Pedometer ---
    uint32_t stepCount;        ///< Cumulative steps since midnight
    float    stepCalories;     ///< Estimated calories burned

    // --- Heart Rate & SpO2 ---
    uint8_t  heartRate;        ///< BPM (0 if invalid)
    uint8_t  spo2;             ///< SpO2 % (0 if invalid)
    bool     hrValid;          ///< True when reading is trusted

    // --- Motion ---
    float    accelX;           ///< m/s² X axis
    float    accelY;           ///< m/s² Y axis
    float    accelZ;           ///< m/s² Z axis
    bool     isTilted;         ///< Wrist raised (wake gesture)
    bool     isShaking;        ///< Shake detected

    // --- Battery ---
    uint8_t  batteryPercent;   ///< 0-100 %
    float    batteryVoltageMV; ///< Raw voltage in mV

    // --- Timestamp ---
    uint32_t lastUpdateMs;     ///< millis() at last update
};

// =============================================================================
// Public API
// =============================================================================

/**
 * @brief  Initialise MPU-6050 and MAX30102.
 *         Must be called after Wire.begin().
 * @return true if all sensors initialised successfully.
 */
bool sensors_init();

/**
 * @brief  Update all sensor readings.  Call every SENSOR_UPDATE_MS from a
 *         FreeRTOS task or the main loop.
 */
void sensors_update();

/**
 * @brief  Return a const reference to the latest sensor snapshot.
 */
const WatchSensorData& sensors_get_data();

// Convenience accessors
uint32_t sensors_get_step_count();
uint8_t  sensors_get_heart_rate();
uint8_t  sensors_get_spo2();
uint8_t  sensors_get_battery_percent();
bool     sensors_is_wrist_raised();
bool     sensors_is_shaking();

/**
 * @brief  Reset step counter (called at midnight or on user request).
 */
void sensors_reset_steps();

/**
 * @brief  Vibrate motor for feedback.
 * @param  duration_ms  Vibration duration in milliseconds.
 */
void vibrate(uint32_t duration_ms);

#endif // SENSORS_H
