#include "drivers/audio_dac.h"

#include "config/audio_config.h"
#include "config/board_pins.h"

#include "driver/i2s_std.h"
#include "freertos/FreeRTOS.h"

static i2s_chan_handle_t tx_channel = NULL;
static uint32_t current_sample_rate = 0;
static bool is_enabled = false;

bool audio_dac_init(void)
{
    if (tx_channel != NULL) {
        return true;
    }

    // Allocate I2S0 Master TX channel with GDMA ring buffer descriptors
    i2s_chan_config_t channel_config = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel_config.dma_desc_num = I2S_DMA_BUFFER_COUNT;
    channel_config.dma_frame_num = I2S_DMA_FRAME_COUNT;
    channel_config.auto_clear_after_cb = true;

    if (i2s_new_channel(&channel_config, &tx_channel, NULL) != ESP_OK) {
        tx_channel = NULL;
        return false;
    }

    // Configure 32-bit stereo Philips I2S; MCLK unused (PCM5102A SCK tied to GND)
    i2s_std_config_t std_config = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(I2S_DEFAULT_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = PIN_DAC_BCLK,
            .ws   = PIN_DAC_LCK,
            .dout = PIN_DAC_DOUT,
            .din  = I2S_GPIO_UNUSED,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv   = false,
            },
        },
    };

    if (i2s_channel_init_std_mode(tx_channel, &std_config) != ESP_OK) {
        i2s_del_channel(tx_channel);
        tx_channel = NULL;
        return false;
    }

    if (i2s_channel_enable(tx_channel) != ESP_OK) {
        i2s_del_channel(tx_channel);
        tx_channel = NULL;
        return false;
    }

    current_sample_rate = I2S_DEFAULT_SAMPLE_RATE;
    is_enabled = true;
    return true;
}

bool audio_dac_set_sample_rate(uint32_t sample_rate)
{
    if (tx_channel == NULL ||
        sample_rate < WAV_MIN_SAMPLE_RATE_HZ ||
        sample_rate > WAV_MAX_SAMPLE_RATE_HZ) {
        return false;
    }

    if (sample_rate == current_sample_rate) {
        return true;
    }

    // ESP-IDF requires disabling the I2S channel before reconfiguring clock dividers
    if (is_enabled) {
        if (i2s_channel_disable(tx_channel) != ESP_OK) {
            return false;
        }
        is_enabled = false;
    }

    i2s_std_clk_config_t clock_config = I2S_STD_CLK_DEFAULT_CONFIG(sample_rate);
    if (i2s_channel_reconfig_std_clock(tx_channel, &clock_config) != ESP_OK) {
        return false;
    }

    if (i2s_channel_enable(tx_channel) != ESP_OK) {
        return false;
    }

    current_sample_rate = sample_rate;
    is_enabled = true;
    return true;
}

bool audio_dac_write(const void *buffer, size_t size_bytes, uint32_t timeout_ms)
{
    if (tx_channel == NULL || !is_enabled || buffer == NULL || size_bytes == 0) {
        return false;
    }

    size_t bytes_written = 0;
    if (i2s_channel_write(tx_channel, buffer, size_bytes, &bytes_written, pdMS_TO_TICKS(timeout_ms)) != ESP_OK) {
        return false;
    }

    return (bytes_written == size_bytes);
}

bool audio_dac_pause(void)
{
    if (tx_channel == NULL) {
        return false;
    }
    if (!is_enabled) {
        return true;
    }
    if (i2s_channel_disable(tx_channel) != ESP_OK) {
        return false;
    }
    is_enabled = false;
    return true;
}

bool audio_dac_resume(void)
{
    if (tx_channel == NULL) {
        return false;
    }
    if (is_enabled) {
        return true;
    }
    if (i2s_channel_enable(tx_channel) != ESP_OK) {
        return false;
    }
    is_enabled = true;
    return true;
}
