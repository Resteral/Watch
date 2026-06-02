/**
 * @file wifi_manager.cpp
 * @brief WiFi connectivity, NTP, OTA, and parent-portal HTTP implementation
 *
 * Required libraries:
 *   - Built-in ESP32 WiFi + HTTPClient
 *   - ArduinoOTA (built into ESP32 Arduino core)
 *   - ArduinoJson ≥6.21 (for JSON serialisation)
 */

#include "wifi_manager.h"

#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoOTA.h>
#include <ArduinoJson.h>
#include <time.h>

#include "config.h"

// =============================================================================
// Private state
// =============================================================================
static WiFiState   s_state            = WiFiState::DISCONNECTED;
static uint32_t    s_lastReconnectMs  = 0;
static uint32_t    s_lastReportMs     = 0;
static bool        s_ntpSynced        = false;
static bool        s_enabled          = true;

// =============================================================================
// Private helpers
// =============================================================================

static void ota_setup()
{
    ArduinoOTA.setHostname(OTA_HOSTNAME);
    ArduinoOTA.setPassword(OTA_PASSWORD);
    ArduinoOTA.setPort(OTA_PORT);

    ArduinoOTA.onStart([]() {
        LOG("OTA: update starting …");
    });
    ArduinoOTA.onEnd([]() {
        LOG("OTA: update complete – rebooting");
    });
    ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
        LOG("OTA: %u%%", progress * 100 / total);
    });
    ArduinoOTA.onError([](ota_error_t error) {
        LOGE("OTA error: %u", error);
    });

    ArduinoOTA.begin();
    LOG("wifi_manager: OTA listening on port %d", OTA_PORT);
}

// =============================================================================
// wifi_manager_init()
// =============================================================================
void wifi_manager_init()
{
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);  // We manage reconnect ourselves

    LOG("wifi_manager_init(): SSID=%s", WIFI_SSID);
    wifi_manager_connect();
}

// =============================================================================
// wifi_manager_connect()
// =============================================================================
bool wifi_manager_connect()
{
    if (!s_enabled) return false;
    if (WiFi.isConnected()) return true;

    s_state = WiFiState::CONNECTING;
    LOG("wifi_manager_connect(): connecting to %s …", WIFI_SSID);

    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    uint32_t start = millis();
    while (!WiFi.isConnected() && (millis() - start) < WIFI_CONNECT_TIMEOUT_MS) {
        delay(200);
    }

    if (WiFi.isConnected()) {
        s_state = WiFiState::CONNECTED;
        LOG("wifi_manager_connect(): connected  IP=%s  RSSI=%d dBm",
            WiFi.localIP().toString().c_str(), WiFi.RSSI());

        ota_setup();

        if (!s_ntpSynced) {
            wifi_manager_sync_ntp();
        }
        return true;
    }

    s_state = WiFiState::DISCONNECTED;
    LOGE("wifi_manager_connect(): FAILED (timeout)");
    return false;
}

// =============================================================================
// wifi_manager_disconnect()
// =============================================================================
void wifi_manager_disconnect()
{
    WiFi.disconnect(true);
    s_state = WiFiState::DISCONNECTED;
    LOG("wifi_manager_disconnect(): disconnected");
}

// =============================================================================
// wifi_manager_get_state() / get_rssi()
// =============================================================================
WiFiState wifi_manager_get_state()
{
    if (WiFi.isConnected()) s_state = WiFiState::CONNECTED;
    return s_state;
}

int8_t wifi_manager_get_rssi()
{
    return WiFi.isConnected() ? (int8_t)WiFi.RSSI() : 0;
}

// =============================================================================
// wifi_manager_sync_ntp()
// =============================================================================
void wifi_manager_sync_ntp()
{
    if (!WiFi.isConnected()) return;

    configTime(NTP_UTC_OFFSET_S, NTP_DAYLIGHT_S, NTP_SERVER1, NTP_SERVER2);

    struct tm timeinfo;
    uint32_t start = millis();
    while (!getLocalTime(&timeinfo) && (millis() - start) < 5000) {
        delay(200);
    }

    if (getLocalTime(&timeinfo)) {
        s_ntpSynced = true;
        LOG("wifi_manager_sync_ntp(): time synced  %02d:%02d:%02d  %04d-%02d-%02d",
            timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec,
            timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday);
    } else {
        LOGE("wifi_manager_sync_ntp(): NTP sync FAILED");
    }
}

// =============================================================================
// wifi_manager_send_sensor_data()
// =============================================================================
int wifi_manager_send_sensor_data(const WatchSensorData& data)
{
    if (!WiFi.isConnected()) return -1;

    // Build JSON payload
    StaticJsonDocument<512> doc;
    doc["device"]    = DEVICE_MODEL;
    doc["steps"]     = data.stepCount;
    doc["heartRate"] = data.heartRate;
    doc["spo2"]      = data.spo2;
    doc["calories"]  = data.stepCalories;
    doc["battery"]   = data.batteryPercent;
    doc["ts"]        = (uint32_t)time(nullptr);

    char jsonBuf[512];
    serializeJson(doc, jsonBuf, sizeof(jsonBuf));

    // Build URL: http://host/path
    String url = "http://";
    url += PARENT_API_HOST;
    url += PARENT_REPORT_URL;

    HTTPClient http;
    http.begin(url);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-API-Key",    PARENT_API_KEY);
    http.setTimeout(8000);

    int code = http.POST(jsonBuf);
    if (code > 0) {
        LOG("wifi_manager_send_sensor_data(): HTTP %d", code);
    } else {
        LOGE("wifi_manager_send_sensor_data(): error %d", code);
    }
    http.end();
    return code;
}

// =============================================================================
// wifi_manager_poll_commands()
// =============================================================================
bool wifi_manager_poll_commands(char* cmdBuf, size_t bufLen)
{
    if (!WiFi.isConnected()) return false;

    String url = "https://";
    url += PARENT_API_HOST;
    url += PARENT_CMD_URL;
    url += "?device=";
    url += DEVICE_MODEL;

    HTTPClient http;
    http.begin(url);
    http.addHeader("X-API-Key", PARENT_API_KEY);
    http.setTimeout(5000);

    int code = http.GET();
    if (code == 200) {
        String body = http.getString();
        if (body.length() > 0 && body.length() < bufLen) {
            memcpy(cmdBuf, body.c_str(), body.length() + 1);
            http.end();
            return true;
        }
    }
    http.end();
    return false;
}

// =============================================================================
// wifi_manager_task()  – call from FreeRTOS WiFi task
// =============================================================================
void wifi_manager_task()
{
    if (!s_enabled) return;

    // Handle OTA
    if (WiFi.isConnected()) {
        ArduinoOTA.handle();
    }

    // Auto-reconnect
    if (!WiFi.isConnected()) {
        uint32_t now = millis();
        if ((now - s_lastReconnectMs) >= WIFI_RECONNECT_INTERVAL_MS) {
            s_lastReconnectMs = now;
            wifi_manager_connect();
        }
    }

    // Periodic sensor data upload
    if (WiFi.isConnected()) {
        uint32_t now = millis();
        if ((now - s_lastReportMs) >= (PARENT_REPORT_INTERVAL_S * 1000UL)) {
            s_lastReportMs = now;
            extern const WatchSensorData& sensors_get_data();
            wifi_manager_send_sensor_data(sensors_get_data());
        }
    }
}

// =============================================================================
// wifi_manager_set_enabled()
// =============================================================================
void wifi_manager_set_enabled(bool enabled)
{
    s_enabled = enabled;
    if (!enabled) {
        wifi_manager_disconnect();
        WiFi.mode(WIFI_OFF);
        LOG("wifi_manager_set_enabled(): WiFi OFF");
    } else {
        WiFi.mode(WIFI_STA);
        wifi_manager_connect();
        LOG("wifi_manager_set_enabled(): WiFi ON");
    }
}
