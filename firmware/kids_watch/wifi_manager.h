/**
 * @file wifi_manager.h
 * @brief WiFi connectivity, parent-portal API, NTP sync, and OTA updates
 */

#pragma once
#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include "config.h"
#include "sensors.h"

// =============================================================================
// Connection state
// =============================================================================
enum class WiFiState {
    DISCONNECTED,
    CONNECTING,
    CONNECTED,
    AP_MODE       ///< Fallback access-point for provisioning
};

// =============================================================================
// Public API
// =============================================================================

/**
 * @brief  Initialise WiFi subsystem, start OTA, and attempt first connection.
 *         Call once in setup() after sensors_init().
 */
void wifi_manager_init();

/**
 * @brief  Periodic task handler – call from the WiFi FreeRTOS task.
 *         Handles reconnect, OTA polling, and periodic data upload.
 */
void wifi_manager_task();

/**
 * @brief  Attempt to connect to the configured SSID.
 * @return true if connected within timeout.
 */
bool wifi_manager_connect();

/**
 * @brief  Disconnect from current AP.
 */
void wifi_manager_disconnect();

/**
 * @brief  Return current WiFi connection state.
 */
WiFiState wifi_manager_get_state();

/**
 * @brief  Return RSSI of current connection (0 when disconnected).
 */
int8_t wifi_manager_get_rssi();

/**
 * @brief  Synchronise system time via NTP.
 *         Blocks until sync is complete or times out (~5 s).
 */
void wifi_manager_sync_ntp();

/**
 * @brief  Upload sensor snapshot to the parent companion API.
 * @param  data  Sensor data to send (JSON encoded internally).
 * @return HTTP response code, or -1 on failure.
 */
int wifi_manager_send_sensor_data(const WatchSensorData& data);

/**
 * @brief  Poll parent API for incoming commands (new alarm, message, etc.).
 * @param  cmdBuf  Buffer to receive raw JSON response.
 * @param  bufLen  Buffer size.
 * @return true if a command was received and placed in cmdBuf.
 */
bool wifi_manager_poll_commands(char* cmdBuf, size_t bufLen);

/**
 * @brief  Enable or disable WiFi radio (saves power when unused).
 */
void wifi_manager_set_enabled(bool enabled);

#endif // WIFI_MANAGER_H
