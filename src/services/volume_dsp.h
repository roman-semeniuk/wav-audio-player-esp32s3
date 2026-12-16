#ifndef VOLUME_DSP_H
#define VOLUME_DSP_H

#include <stddef.h>
#include <stdint.h>

/**
 * @brief Initialize software volume state to VOLUME_DEFAULT_PERCENT.
 */
void volume_dsp_init(void);

/**
 * @brief Set target playback volume percentage (clamped to 0..100%).
 *
 * Maps 0..100% linearly onto 0.0..VOLUME_MAX_GAIN to prevent PAM8403 clipping.
 *
 * @param percent Target volume level in percent.
 */
void volume_dsp_set_percent(int percent);

/**
 * @brief Get current target volume level in percent (0..100).
 *
 * @return Current volume percentage.
 */
uint8_t volume_dsp_get_percent(void);

/**
 * @brief Apply exponential volume smoothing and expand 16-bit PCM to 32-bit stereo.
 *
 * Converts mono (1 ch) or stereo (2 ch) 16-bit WAV frames into interleaved
 * 32-bit stereo I2S frames while preserving full 16-bit dynamic range at low volumes.
 *
 * @param input_pcm16     Source buffer of 16-bit signed PCM samples.
 * @param output_stereo32 Destination buffer for 32-bit stereo frames (2 * frame_count items).
 * @param frame_count     Number of audio sample frames to process.
 * @param num_channels    Channel count of input stream (1 = Mono, 2 = Stereo).
 */
void volume_dsp_process(const int16_t *input_pcm16,
                        int32_t *output_stereo32,
                        size_t frame_count,
                        uint16_t num_channels);

#endif // VOLUME_DSP_H
