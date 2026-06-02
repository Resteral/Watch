/**
 * @file audio.h
 * @brief I2S audio output (MAX98357A speaker amp) and input (INMP441 mic)
 *
 * Provides:
 *   - Tone / melody generation via speaker
 *   - Startup chime and alert sound effects
 *   - Microphone recording into a ring buffer
 *   - Volume control
 */

#pragma once
#ifndef AUDIO_H
#define AUDIO_H

#include <Arduino.h>
#include "config.h"

// =============================================================================
// Public API – Speaker
// =============================================================================

/**
 * @brief  Initialise I2S TX (speaker) and RX (microphone) peripherals.
 */
void audio_init();

/**
 * @brief  Play a single square-wave tone through the speaker.
 * @param  freq_hz     Frequency in Hz (0 = silence/rest).
 * @param  duration_ms Duration in milliseconds.
 */
void audio_play_tone(uint16_t freq_hz, uint32_t duration_ms);

/**
 * @brief  Play startup chime (melodic sequence).
 */
void audio_play_startup_chime();

/**
 * @brief  Play alert / notification beep.
 */
void audio_play_alert_sound();

/**
 * @brief  Play a short confirmation tick/click.
 */
void audio_play_tick();

/**
 * @brief  Set speaker volume.
 * @param  volume  0 (mute) … 100 (maximum).
 */
void audio_set_volume(uint8_t volume);

/**
 * @brief  Get current volume level (0-100).
 */
uint8_t audio_get_volume();

// =============================================================================
// Public API – Microphone
// =============================================================================

/**
 * @brief  Start capturing audio from the INMP441 microphone.
 *         Audio is stored in an internal ring buffer.
 */
void audio_start_recording();

/**
 * @brief  Stop microphone capture.
 */
void audio_stop_recording();

/**
 * @brief  Check whether recording is currently active.
 */
bool audio_is_recording();

/**
 * @brief  Copy the recorded audio buffer out for processing.
 * @param  out      Pointer to destination buffer.
 * @param  max_len  Maximum number of int16_t samples to copy.
 * @return Number of int16_t samples actually copied.
 */
uint32_t audio_get_audio_buffer(int16_t* out, uint32_t max_len);

/**
 * @brief  Return the RMS energy of the last captured window
 *         (used for wake-word energy detection).
 */
uint32_t audio_get_rms_energy();

#endif // AUDIO_H
