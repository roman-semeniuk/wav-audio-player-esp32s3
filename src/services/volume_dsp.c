#include "services/volume_dsp.h"
#include "config/audio_config.h"

// Shift factor (2^16) placing 16-bit PCM into upper bits of a 32-bit DAC sample
#define PCM16_TO_PCM32_SCALE  65536.0f

static volatile uint8_t current_percent = VOLUME_DEFAULT_PERCENT;
static volatile float target_gain = 0.0f;
static float current_gain = 0.0f;

static float percent_to_gain(uint8_t percent)
{
    return ((float)percent / 100.0f) * VOLUME_MAX_GAIN;
}

void volume_dsp_init(void)
{
    current_percent = VOLUME_DEFAULT_PERCENT;
    target_gain = percent_to_gain(VOLUME_DEFAULT_PERCENT);
    current_gain = target_gain;
}

void volume_dsp_set_percent(int percent)
{
    if (percent < 0) {
        percent = 0;
    } else if (percent > 100) {
        percent = 100;
    }

    current_percent = (uint8_t)percent;
    target_gain = percent_to_gain(current_percent);
}

uint8_t volume_dsp_get_percent(void)
{
    return current_percent;
}

void volume_dsp_process(const int16_t *input_pcm16,
                        int32_t *output_stereo32,
                        size_t frame_count,
                        uint16_t num_channels)
{
    if (input_pcm16 == NULL || output_stereo32 == NULL || frame_count == 0) {
        return;
    }

    float goal_gain = target_gain;

    if (num_channels == 2) {
        for (size_t i = 0; i < frame_count; i++) {
            // One-pole exponential smoothing filter prevents clicks during volume changes
            current_gain += VOLUME_SMOOTH_ALPHA * (goal_gain - current_gain);
            float scale = current_gain * PCM16_TO_PCM32_SCALE;

            int16_t left  = input_pcm16[2 * i];
            int16_t right = input_pcm16[2 * i + 1];

            output_stereo32[2 * i]     = (int32_t)((float)left * scale);
            output_stereo32[2 * i + 1] = (int32_t)((float)right * scale);
        }
    } else if (num_channels == 1) {
        for (size_t i = 0; i < frame_count; i++) {
            current_gain += VOLUME_SMOOTH_ALPHA * (goal_gain - current_gain);
            float scale = current_gain * PCM16_TO_PCM32_SCALE;

            int32_t sample32 = (int32_t)((float)input_pcm16[i] * scale);

            // Duplicate mono sample across both Left and Right DAC channels
            output_stereo32[2 * i]     = sample32;
            output_stereo32[2 * i + 1] = sample32;
        }
    }
}
