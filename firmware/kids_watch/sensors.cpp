/**
 * @file sensors.cpp
 * @brief IMU (MPU-6050) and HR/SpO2 (MAX30102) sensor implementation
 *
 * Required libraries:
 *   - electroniccats/MPU6050          (I2C driver)
 *   - sparkfun/SparkFun MAX3010x      (HR/SpO2 driver + algorithm)
 */

#include "sensors.h"

#include <Wire.h>
#include <MPU6050.h>
#include <MAX30105.h>          // SparkFun MAX3010x library
#include "heartRate.h"         // SparkFun beat-detection helper
#include "spo2_algorithm.h"    // SparkFun SpO2 algorithm

#include "config.h"

// =============================================================================
// Private: sensor objects
// =============================================================================
static MPU6050   s_imu;
static MAX30105  s_hrSensor;

// =============================================================================
// Private: step counting state
// =============================================================================
static volatile uint32_t s_stepCount     = 0;
static volatile bool     s_stepFlag      = false;
static float             s_prevMag       = 0.0f;
static uint32_t          s_lastStepMs    = 0;

// =============================================================================
// Private: HR algorithm state
// =============================================================================
// SparkFun algorithm buffers (length = HR_BUFFER_LEN)
static uint32_t s_irBuffer[HR_BUFFER_LEN];
static uint32_t s_redBuffer[HR_BUFFER_LEN];
static int32_t  s_spo2Value      = 0;
static int8_t   s_spo2Valid      = 0;
static int32_t  s_heartRateValue = 0;
static int8_t   s_hrValid        = 0;
static uint8_t  s_bufIndex       = 0;

// Beat detection state (byte-level ring buffer from SparkFun heartRate.h)
static byte     s_beatAvg        = 0;

// =============================================================================
// Private: aggregated data
// =============================================================================
static WatchSensorData s_data = {};

// =============================================================================
// Private helpers
// =============================================================================

/** Read raw accelerometer magnitude (g units) from MPU-6050. */
static float read_accel_magnitude()
{
    int16_t ax, ay, az, gx, gy, gz;
    s_imu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);

    // Scale to g (±2g FS → 16384 LSB/g)
    float gx_f = (float)ax / 16384.0f;
    float gy_f = (float)ay / 16384.0f;
    float gz_f = (float)az / 16384.0f;

    s_data.accelX = gx_f * 9.81f;
    s_data.accelY = gy_f * 9.81f;
    s_data.accelZ = gz_f * 9.81f;

    return sqrtf(gx_f * gx_f + gy_f * gy_f + gz_f * gz_f);
}

/** Simple peak-detection pedometer algorithm. */
static void update_step_counter()
{
    float mag = read_accel_magnitude();
    float delta = fabsf(mag - s_prevMag);
    s_prevMag = mag;

    uint32_t now = millis();
    if (delta > STEP_THRESHOLD && (now - s_lastStepMs) > STEP_DEBOUNCE_MS) {
        s_stepCount++;
        s_lastStepMs = now;
        // Calories: ~0.04 kcal per step (rough estimate)
        s_data.stepCalories = s_stepCount * 0.04f;
    }
    s_data.stepCount = s_stepCount;

    // Tilt detection – wrist raised (Z-axis pointing upward)
    int16_t ax, ay, az, gx, gy, gz;
    s_imu.getMotion6(&ax, &ay, &az, &gx, &gy, &gz);
    float z_g = (float)az / 16384.0f;
    s_data.isTilted = (z_g > 0.7f);   // ≥45° tilt toward face

    // Shake detection – high-frequency acceleration bursts
    s_data.isShaking = (mag > 2.5f);
}

/** Update battery percent from ADC reading. */
static void update_battery()
{
    uint32_t sum = 0;
    for (int i = 0; i < BATTERY_ADC_SAMPLES; i++) {
        sum += analogReadMilliVolts(PIN_BATTERY_ADC);
    }
    float avgMV  = (float)sum / BATTERY_ADC_SAMPLES;
    float vbatMV = avgMV * BATTERY_DIVIDER;

    s_data.batteryVoltageMV = vbatMV;
    // Clamp and map to 0-100 %
    float clamped = constrain(vbatMV, BATTERY_EMPTY_MV, BATTERY_FULL_MV);
    s_data.batteryPercent = (uint8_t)(
        (clamped - BATTERY_EMPTY_MV) / (float)(BATTERY_FULL_MV - BATTERY_EMPTY_MV) * 100.0f
    );
}

/** Fill HR buffers and run SparkFun SpO2 algorithm. */
static void update_hr_spo2()
{
    // Collect HR_BUFFER_LEN samples then run algorithm
    static uint8_t samplesSinceCalc = 0;

    if (s_hrSensor.available()) {
        s_irBuffer[s_bufIndex]  = s_hrSensor.getIR();
        s_redBuffer[s_bufIndex] = s_hrSensor.getRed();
        s_hrSensor.nextSample();

        // Beat detection (returns BPM average from SparkFun heartRate.h)
        if (checkForBeat(s_irBuffer[s_bufIndex])) {
            // Instant BPM from beat-detection ISR-like helper
            // (kept lightweight here – real timing in checkForBeat)
        }

        s_bufIndex = (s_bufIndex + 1) % HR_BUFFER_LEN;
        samplesSinceCalc++;

        // Run full algorithm every quarter buffer
        if (samplesSinceCalc >= (HR_BUFFER_LEN / 4)) {
            samplesSinceCalc = 0;
            maxim_heart_rate_and_oxygen_saturation(
                s_irBuffer, HR_BUFFER_LEN,
                s_redBuffer,
                &s_spo2Value, &s_spo2Valid,
                &s_heartRateValue, &s_hrValid
            );

            if (s_hrValid && s_heartRateValue > 30 && s_heartRateValue < 220) {
                s_data.heartRate = (uint8_t)s_heartRateValue;
                s_data.hrValid   = true;
            } else {
                s_data.hrValid = false;
            }

            if (s_spo2Valid && s_spo2Value > 80 && s_spo2Value <= 100) {
                s_data.spo2 = (uint8_t)s_spo2Value;
            }
        }
    }
}

// =============================================================================
// sensors_init()
// =============================================================================
bool sensors_init()
{
    bool ok = true;

    // --- MPU-6050 ------------------------------------------------------------
    s_imu.initialize();
    if (!s_imu.testConnection()) {
        LOGE("sensors_init(): MPU-6050 connection FAILED");
        ok = false;
    } else {
        // Configure: ±2g, 50 Hz DLPF
        s_imu.setFullScaleAccelRange(MPU6050_ACCEL_FS_2);
        s_imu.setFullScaleGyroRange(MPU6050_GYRO_FS_250);
        s_imu.setDLPFMode(MPU6050_DLPF_BW_20);
        LOG("sensors_init(): MPU-6050 OK");
    }

    // --- MAX30102 ------------------------------------------------------------
    if (!s_hrSensor.begin(Wire, I2C_FREQ_HZ)) {
        LOGE("sensors_init(): MAX30102 begin() FAILED");
        ok = false;
    } else {
        s_hrSensor.setup(
            HR_LED_POWER,   // LED brightness
            HR_FIFO_AVG,    // Avg samples
            2,              // Mode: RED + IR
            HR_SAMPLE_RATE, // Sample rate
            411,            // Pulse width µs
            4096            // ADC range
        );
        LOG("sensors_init(): MAX30102 OK");
    }

    // --- Vibration motor pin -------------------------------------------------
    pinMode(PIN_VIBE, OUTPUT);
    digitalWrite(PIN_VIBE, LOW);

    // --- Battery ADC ---------------------------------------------------------
    analogReadResolution(12);
    analogSetAttenuation(ADC_11db);  // Allows reading up to ~3.3 V

    memset(&s_data, 0, sizeof(s_data));
    s_data.batteryPercent = 100;  // Assume full until first reading

    return ok;
}

// =============================================================================
// sensors_update()
// =============================================================================
void sensors_update()
{
    update_step_counter();
    update_hr_spo2();
    update_battery();
    s_data.lastUpdateMs = millis();
}

// =============================================================================
// Accessors
// =============================================================================
const WatchSensorData& sensors_get_data()         { return s_data; }
uint32_t sensors_get_step_count()                  { return s_data.stepCount; }
uint8_t  sensors_get_heart_rate()                  { return s_data.heartRate; }
uint8_t  sensors_get_spo2()                        { return s_data.spo2; }
uint8_t  sensors_get_battery_percent()             { return s_data.batteryPercent; }
bool     sensors_is_wrist_raised()                 { return s_data.isTilted; }
bool     sensors_is_shaking()                      { return s_data.isShaking; }

void sensors_reset_steps()
{
    s_stepCount        = 0;
    s_data.stepCount   = 0;
    s_data.stepCalories= 0;
    LOG("sensors_reset_steps(): step counter reset");
}

// =============================================================================
// vibrate()
// =============================================================================
void vibrate(uint32_t duration_ms)
{
    digitalWrite(PIN_VIBE, HIGH);
    delay(duration_ms);
    digitalWrite(PIN_VIBE, LOW);
}
