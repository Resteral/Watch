/**
 * @file audio.cpp
 * @brief I2S audio implementation for MAX98357A speaker and INMP441 mic
 *
 * Uses the ESP-IDF I2S driver via the Arduino ESP32 HAL.
 * TX (speaker) and RX (microphone) use separate I2S ports to allow
 * simultaneous monitoring while playing audio.
 */

#include "audio.h"

#include <driver/i2s.h>
#include "config.h"

// =============================================================================
// Private: state
// =============================================================================
static uint8_t  s_volume         = 70;    // Default volume 70 %
static bool     s_recording      = false;

// Ring buffer for microphone samples (holds ~3 s at 16 kHz mono int16)
static const uint32_t REC_BUF_SAMPLES = I2S_SAMPLE_RATE * 3; // 3 s
static int16_t  s_recBuffer[REC_BUF_SAMPLES];
static uint32_t s_recHead        = 0;   // Write index
static uint32_t s_recCount       = 0;   // Samples captured

// =============================================================================
// Private: I2S port configs
// =============================================================================

static void init_i2s_tx()
{
    i2s_config_t tx_cfg = {
        .mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
        .sample_rate          = I2S_SAMPLE_RATE,
        .bits_per_sample      = (i2s_bits_per_sample_t)I2S_BITS_PER_SAMPLE,
        .channel_format       = I2S_CHANNEL_FMT_ONLY_LEFT,   // Mono
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count        = 4,
        .dma_buf_len          = I2S_TX_BUF_LEN,
        .use_apll             = false,
        .tx_desc_auto_clear   = true,
        .fixed_mclk           = 0
    };

    i2s_pin_config_t tx_pins = {
        .mck_io_num   = I2S_PIN_NO_CHANGE,
        .bck_io_num   = PIN_I2S_TX_BCLK,
        .ws_io_num    = PIN_I2S_TX_LRCLK,
        .data_out_num = PIN_I2S_TX_DOUT,
        .data_in_num  = I2S_PIN_NO_CHANGE
    };

    ESP_ERROR_CHECK(i2s_driver_install(I2S_TX_PORT, &tx_cfg, 0, nullptr));
    ESP_ERROR_CHECK(i2s_set_pin(I2S_TX_PORT, &tx_pins));
    i2s_zero_dma_buffer(I2S_TX_PORT);

    LOG("audio: I2S TX (speaker) initialised on port %d", I2S_TX_PORT);
}

static void init_i2s_rx()
{
    i2s_config_t rx_cfg = {
        .mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate          = I2S_SAMPLE_RATE,
        .bits_per_sample      = (i2s_bits_per_sample_t)I2S_BITS_PER_SAMPLE,
        .channel_format       = I2S_CHANNEL_FMT_ONLY_LEFT,   // INMP441 on left channel
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count        = 4,
        .dma_buf_len          = I2S_RX_BUF_LEN,
        .use_apll             = false,
        .tx_desc_auto_clear   = false,
        .fixed_mclk           = 0
    };

    i2s_pin_config_t rx_pins = {
        .mck_io_num   = I2S_PIN_NO_CHANGE,
        .bck_io_num   = PIN_I2S_RX_SCK,
        .ws_io_num    = PIN_I2S_RX_WS,
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num  = PIN_I2S_RX_SD
    };

    ESP_ERROR_CHECK(i2s_driver_install(I2S_RX_PORT, &rx_cfg, 0, nullptr));
    ESP_ERROR_CHECK(i2s_set_pin(I2S_RX_PORT, &rx_pins));

    LOG("audio: I2S RX (mic) initialised on port %d", I2S_RX_PORT);
}

// =============================================================================
// audio_init()
// =============================================================================
void audio_init()
{
    init_i2s_tx();
    init_i2s_rx();
}

// =============================================================================
// audio_play_tone()
// =============================================================================
/**
 * Generates a simple square wave by toggling between +amplitude and -amplitude
 * samples at the requested frequency, then writes to I2S DMA.
 */
void audio_play_tone(uint16_t freq_hz, uint32_t duration_ms)
{
    if (freq_hz == 0) {
        // Rest – output silence
        uint32_t silenceSamples = (I2S_SAMPLE_RATE * duration_ms) / 1000;
        static int16_t silenceBuf[I2S_TX_BUF_LEN] = {0};
        size_t written = 0;
        while (silenceSamples > 0) {
            uint32_t chunk = min(silenceSamples, (uint32_t)I2S_TX_BUF_LEN);
            i2s_write(I2S_TX_PORT, silenceBuf, chunk * sizeof(int16_t), &written, portMAX_DELAY);
            silenceSamples -= chunk;
        }
        return;
    }

    // Scale amplitude by volume (0-100 → 0-32767)
    int16_t amplitude = (int16_t)((s_volume / 100.0f) * 28000.0f);

    uint32_t totalSamples = (I2S_SAMPLE_RATE * duration_ms) / 1000;
    uint32_t halfPeriod   = I2S_SAMPLE_RATE / (2 * freq_hz);
    if (halfPeriod < 1) halfPeriod = 1;

    static int16_t txBuf[I2S_TX_BUF_LEN];
    uint32_t phase     = 0;
    uint32_t remaining = totalSamples;
    bool     high      = true;

    while (remaining > 0) {
        uint32_t chunk = min(remaining, (uint32_t)I2S_TX_BUF_LEN);
        for (uint32_t i = 0; i < chunk; i++) {
            txBuf[i] = high ? amplitude : -amplitude;
            phase++;
            if (phase >= halfPeriod) {
                phase = 0;
                high  = !high;
            }
        }
        size_t written = 0;
        i2s_write(I2S_TX_PORT, txBuf, chunk * sizeof(int16_t), &written, portMAX_DELAY);
        remaining -= chunk;
    }
}

// =============================================================================
// audio_play_startup_chime()
// =============================================================================
/**
 * Plays a friendly ascending melody:  C5 – E5 – G5 – C6
 */
void audio_play_startup_chime()
{
    struct Note { uint16_t freq; uint32_t dur; };
    static const Note melody[] = {
        { 523,  120 },  // C5
        { 0,     40 },  // rest
        { 659,  120 },  // E5
        { 0,     40 },
        { 784,  120 },  // G5
        { 0,     40 },
        { 1047, 300 },  // C6 (hold)
        { 0,     60 },
    };
    for (const auto& n : melody) {
        audio_play_tone(n.freq, n.dur);
    }
}

// =============================================================================
// audio_play_alert_sound()
// =============================================================================
void audio_play_alert_sound()
{
    for (int i = 0; i < 3; i++) {
        audio_play_tone(880, 100);  // A5
        audio_play_tone(0,    50);  // rest
    }
}

// =============================================================================
// audio_play_tick()
// =============================================================================
void audio_play_tick()
{
    audio_play_tone(1200, 30);
}

// =============================================================================
// Volume control
// =============================================================================
void    audio_set_volume(uint8_t volume) { s_volume = constrain(volume, 0, 100); }
uint8_t audio_get_volume()               { return s_volume; }

// =============================================================================
// Microphone recording
// =============================================================================
void audio_start_recording()
{
    s_recHead  = 0;
    s_recCount = 0;
    s_recording = true;
    LOG("audio: recording started");
}

void audio_stop_recording()
{
    s_recording = false;
    LOG("audio: recording stopped – %lu samples captured", (unsigned long)s_recCount);
}

bool audio_is_recording() { return s_recording; }

/**
 * This function must be polled from a task while recording == true.
 * It drains the I2S RX DMA and fills the ring buffer.
 */
void audio_record_poll()
{
    if (!s_recording) return;

    static int16_t rxBuf[I2S_RX_BUF_LEN];
    size_t bytesRead = 0;

    esp_err_t err = i2s_read(I2S_RX_PORT, rxBuf,
                              sizeof(rxBuf), &bytesRead, 0);
    if (err != ESP_OK || bytesRead == 0) return;

    uint32_t samplesRead = bytesRead / sizeof(int16_t);
    for (uint32_t i = 0; i < samplesRead; i++) {
        if (s_recCount >= REC_BUF_SAMPLES) {
            // Buffer full – stop automatically
            s_recording = false;
            return;
        }
        s_recBuffer[s_recHead] = rxBuf[i];
        s_recHead = (s_recHead + 1) % REC_BUF_SAMPLES;
        s_recCount++;
    }
}

uint32_t audio_get_audio_buffer(int16_t* out, uint32_t max_len)
{
    uint32_t copy = min(s_recCount, max_len);
    memcpy(out, s_recBuffer, copy * sizeof(int16_t));
    return copy;
}

uint32_t audio_get_rms_energy()
{
    if (s_recCount == 0) return 0;
    uint64_t sum = 0;
    for (uint32_t i = 0; i < s_recCount; i++) {
        int32_t s = s_recBuffer[i];
        sum += (uint64_t)(s * s);
    }
    return (uint32_t)sqrtf((float)(sum / s_recCount));
}
