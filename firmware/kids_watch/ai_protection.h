/**
 * @file ai_protection.h
 * @brief ESP32 Hardware AI Protection Dongle Core
 * 
 * Configures the real-time biometric analysis and physical human-presence 
 * validation algorithms using heart rate, SpO2, and accelerometer micro-vibrations.
 */

#pragma once
#ifndef AI_PROTECTION_H
#define AI_PROTECTION_H

#include <Arduino.h>
#include "config.h"

// Biometric heuristic limits
#define MIN_HUMAN_BPM        45
#define MAX_HUMAN_BPM        145
#define MIN_HUMAN_SPO2       90
#define TREMOR_VARIANCE_MIN  0.005f  // Minimum micro-shaking noise (proves human holding, not flat desk)
#define TREMOR_VARIANCE_MAX  1.800f  // Upper bound to prevent active mechanical macro-shaking scripts

// LED Status States
enum LEDState {
    LED_CONNECTING,     // Breathing blue
    LED_HUMAN_VERIFIED, // Neon cyber-green
    LED_TRANSMITTING,   // Flashing purple
    LED_THREAT_ALERT    // Pulsing bright red (missing pulse or robotic telemetry)
};

// Telemetry structure sent to MassDev endpoint
struct HardwareTelemetry {
    char deviceId[16];
    int heartRate;
    int spo2;
    float accelVarianceX;
    float accelVarianceY;
    float accelVarianceZ;
    bool isTilted;
    bool isShaking;
    int batteryLevel;
    bool humanPresenceVerified;
};

// Core Functions
void initAIProtection();
void updateAIProtectionSensors();
bool verifyHumanPresenceHeuristics();
void transmitTelemetryToMassDev();
void updateStatusLED(LEDState state);

#endif // AI_PROTECTION_H
