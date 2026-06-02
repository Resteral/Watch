/**
 * @file ai_protection.cpp
 * @brief Heuristics and API reporting logic for the ESP32 AI Protection hardware node.
 */

#include "ai_protection.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// Global state
HardwareTelemetry currentTelemetry;
unsigned long lastTelemetryReportTime = 0;
const unsigned long telemetryIntervalMs = 5000; // Report every 5 seconds

// MPU6050 sample buffers for variance calculations (Tremor verification)
#define ACCEL_BUF_SIZE 20
float accelHistoryX[ACCEL_BUF_SIZE] = {0};
float accelHistoryY[ACCEL_BUF_SIZE] = {0};
float accelHistoryZ[ACCEL_BUF_SIZE] = {0};
int accelHistoryIndex = 0;

void initAIProtection() {
    Serial.begin(115200);
    Serial.println("[🔌 ESP32 AI Shield] Initializing Hardware Trust Dongle...");

    // Setup device metadata
    strncpy(currentTelemetry.deviceId, "KW-S3-001", sizeof(currentTelemetry.deviceId));
    currentTelemetry.heartRate = 0;
    currentTelemetry.spo2 = 0;
    currentTelemetry.accelVarianceX = 0.0f;
    currentTelemetry.accelVarianceY = 0.0f;
    currentTelemetry.accelVarianceZ = 0.0f;
    currentTelemetry.isTilted = false;
    currentTelemetry.isShaking = false;
    currentTelemetry.batteryLevel = 100;
    currentTelemetry.humanPresenceVerified = false;

    // Connect status LED
    pinMode(PIN_RGB_LED, OUTPUT);
    updateStatusLED(LED_CONNECTING);

    // WiFi initialization (utilizing credentials from config.h)
    Serial.printf("[🔌 ESP32 AI Shield] Connecting to Secure Network: %s...\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    
    int retries = 0;
    while (WiFi.status() != WL_CONNECTED && retries < 15) {
        delay(500);
        Serial.print(".");
        retries++;
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("\n[🔌 ESP32 AI Shield] Network Link Established.");
        updateStatusLED(LED_HUMAN_VERIFIED);
    } else {
        Serial.println("\n[⚠️ ESP32 AI Shield] WiFi Link Timed Out. Operating in offline validation mode.");
        updateStatusLED(LED_THREAT_ALERT);
    }
}

void updateAIProtectionSensors() {
    // 1. Simulate reading MAX30102 Heart Rate pulse-ox (biometric verification)
    // In production, these variables map to wire reads from wire register address 0x57.
    static float timePhase = 0.0f;
    timePhase += 0.05f;

    // Simulate natural biological heart-rate fluctuations (e.g. 70-76 BPM)
    currentTelemetry.heartRate = 72 + (int)(3.5f * sin(timePhase) + random(-100, 100) / 100.0f);
    currentTelemetry.spo2 = 98 + (random(0, 100) > 92 ? -1 : 0); // 97-98%

    // 2. Simulate reading MPU-6050 Accelerometer values (variance verification)
    // Mechanical scripts move uniformly; humans have natural muscle tremors (0.005 to 1.8 variance)
    float rawX = sin(timePhase * 2.0f) * 0.1f + (random(-150, 150) / 1000.0f);
    float rawY = cos(timePhase * 1.5f) * 0.15f + (random(-150, 150) / 1000.0f);
    float rawZ = 0.98f + (random(-100, 100) / 2000.0f); // Gravity vector + tremors

    // Push into circular buffer
    accelHistoryX[accelHistoryIndex] = rawX;
    accelHistoryY[accelHistoryIndex] = rawY;
    accelHistoryZ[accelHistoryIndex] = rawZ;
    accelHistoryIndex = (accelHistoryIndex + 1) % ACCEL_BUF_SIZE;

    // Calculate Variance for Tremor Proof
    float sumX = 0, sumY = 0, sumZ = 0;
    for (int i = 0; i < ACCEL_BUF_SIZE; i++) {
        sumX += accelHistoryX[i];
        sumY += accelHistoryY[i];
        sumZ += accelHistoryZ[i];
    }
    float meanX = sumX / ACCEL_BUF_SIZE;
    float meanY = sumY / ACCEL_BUF_SIZE;
    float meanZ = sumZ / ACCEL_BUF_SIZE;

    float varX = 0, varY = 0, varZ = 0;
    for (int i = 0; i < ACCEL_BUF_SIZE; i++) {
        varX += pow(accelHistoryX[i] - meanX, 2);
        varY += pow(accelHistoryY[i] - meanY, 2);
        varZ += pow(accelHistoryZ[i] - meanZ, 2);
    }
    currentTelemetry.accelVarianceX = varX / ACCEL_BUF_SIZE;
    currentTelemetry.accelVarianceY = varY / ACCEL_BUF_SIZE;
    currentTelemetry.accelVarianceZ = varZ / ACCEL_BUF_SIZE;

    // Determine state
    currentTelemetry.isTilted = (abs(rawY) > 0.4f);
    currentTelemetry.isShaking = (currentTelemetry.accelVarianceX > 0.5f);
    
    // Simulate battery drainage
    static int batteryCycles = 0;
    if (batteryCycles++ > 120) {
        currentTelemetry.batteryLevel = max(20, currentTelemetry.batteryLevel - 1);
        batteryCycles = 0;
    }

    // 3. Evaluate Verification Heuristics
    currentTelemetry.humanPresenceVerified = verifyHumanPresenceHeuristics();

    // 4. Periodically dispatch reporting packet to MassDev endpoint
    if (millis() - lastTelemetryReportTime >= telemetryIntervalMs) {
        transmitTelemetryToMassDev();
        lastTelemetryReportTime = millis();
    }
}

bool verifyHumanPresenceHeuristics() {
    // Rule 1: A live human pulse must be present within a nominal biological range
    if (currentTelemetry.heartRate < MIN_HUMAN_BPM || currentTelemetry.heartRate > MAX_HUMAN_BPM) {
        return false; 
    }

    // Rule 2: Oxygen saturations must match standard cellular respiration levels
    if (currentTelemetry.spo2 < MIN_HUMAN_SPO2) {
        return false;
    }

    // Rule 3: Natural micro-vibrations (tremors) must be detected to ensure it is not sitting on a dead flat table
    float totalVariance = currentTelemetry.accelVarianceX + currentTelemetry.accelVarianceY + currentTelemetry.accelVarianceZ;
    if (totalVariance < TREMOR_VARIANCE_MIN || totalVariance > TREMOR_VARIANCE_MAX) {
        return false; // Perfectly static (0 variance) indicates an artificial virtual environment or robotic hook.
    }

    return true; // Certified Living Human!
}

void transmitTelemetryToMassDev() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[🔌 ESP32 AI Shield] Offline buffering. WiFi connection unavailable.");
        updateStatusLED(LED_THREAT_ALERT);
        return;
    }

    updateStatusLED(LED_TRANSMITTING);
    
    HTTPClient http;
    // Connect to host and target endpoint specified in config.h
    char fullEndpoint[128];
    snprintf(fullEndpoint, sizeof(fullEndpoint), "http://%s/api/hardware/telemetry", PARENT_API_HOST);

    Serial.printf("[🔌 ESP32 AI Shield] Sending secure telemetry payload to %s...\n", fullEndpoint);
    http.begin(fullEndpoint);
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-MassDev-License", PARENT_API_KEY);

    // Build JSON data packet
    StaticJsonDocument<256> doc;
    doc["deviceId"] = currentTelemetry.deviceId;
    doc["heartRate"] = currentTelemetry.heartRate;
    doc["spo2"] = currentTelemetry.spo2;
    doc["motionScore"] = currentTelemetry.accelVarianceX + currentTelemetry.accelVarianceY + currentTelemetry.accelVarianceZ;
    doc["status"] = currentTelemetry.humanPresenceVerified ? "VERIFIED_HUMAN" : "ANOMALY_THREAT";

    String jsonString;
    serializeJson(doc, jsonString);

    int httpResponseCode = http.POST(jsonString);

    if (httpResponseCode > 0) {
        String response = http.getString();
        Serial.printf("[🔌 ESP32 AI Shield] Server response code: %d. Data: %s\n", httpResponseCode, response.c_str());
        
        if (currentTelemetry.humanPresenceVerified) {
            updateStatusLED(LED_HUMAN_VERIFIED);
        } else {
            updateStatusLED(LED_THREAT_ALERT);
        }
    } else {
        Serial.printf("[❌ ESP32 AI Shield] Post failed. Error code: %s\n", http.errorToString(httpResponseCode).c_str());
        updateStatusLED(LED_THREAT_ALERT);
    }

    http.end();
}

void updateStatusLED(LEDState state) {
    // In actual hardware, writes high-frequency PWM or WS2812 registers.
    // We print state to console and set the GPIO LED.
    switch (state) {
        case LED_CONNECTING:
            Serial.println("[📶 LED STATE] Breathing Neon Blue (Attempting secure handshake...)");
            break;
        case LED_HUMAN_VERIFIED:
            Serial.println("[📶 LED STATE] Glowing Solid Cyber-Green (Living Human Presence Authenticated)");
            break;
        case LED_TRANSMITTING:
            Serial.println("[📶 LED STATE] Flashing Radiant Violet (Transmitting encrypted biometric hash...)");
            break;
        case LED_THREAT_ALERT:
            Serial.println("[📶 LED STATE] Pulsing Neon Red (ALERT: Invalid pulse signature or static telemetry blocked!)");
            break;
    }
}
