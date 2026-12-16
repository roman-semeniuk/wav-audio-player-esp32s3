#ifndef AUDIO_DAC_H
#define AUDIO_DAC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/**
 * @brief Initialize I2S0 peripheral in 32-bit stereo Master TX mode with GDMA.
 *
 * Configures Philips standard I2S framing for GY-PCM5102A without MCLK
 * (DAC recovers system clock from BCLK via internal PLL).
 *
 * @return true if I2S channel and DMA buffers initialized, false on error.
 */
bool audio_dac_init(void);

/**
 * @brief Dynamically update I2S sampling frequency to match the current WAV track.
 *
 * Skips hardware reconfiguration if the requested rate is already active.
 *
 * @param sample_rate Target sampling rate in Hz (e.g., 44100, 48000).
 * @return true if clock updated (or unchanged), false on error.
 */
bool audio_dac_set_sample_rate(uint32_t sample_rate);

/**
 * @brief Write a block of 32-bit stereo PCM samples into the I2S GDMA ring buffer.
 *
 * Blocks the calling RTOS task without CPU polling while DMA descriptors are full.
 *
 * @param buffer     Pointer to interleaved 32-bit stereo PCM data.
 * @param size_bytes Number of bytes to transmit.
 * @param timeout_ms Maximum block time in milliseconds.
 * @return true if all bytes were queued to DMA, false on timeout or error.
 */
bool audio_dac_write(const void *buffer, size_t size_bytes, uint32_t timeout_ms);

/**
 * @brief Pause I2S DMA transmission (silences DAC output immediately).
 *
 * @return true on success, false if DAC is not initialized.
 */
bool audio_dac_pause(void);

/**
 * @brief Resume I2S DMA transmission after pause.
 *
 * @return true on success, false if DAC is not initialized.
 */
bool audio_dac_resume(void);

#endif // AUDIO_DAC_H
