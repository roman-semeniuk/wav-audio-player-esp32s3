#ifndef AUDIO_CONFIG_H
#define AUDIO_CONFIG_H

// MicroSD SPI & FATFS configuration
// 10 MHz clock for stable signals on perfboard
#define SD_MOUNT_POINT          "/sdcard"
#define SD_SPI_MAX_FREQ_KHZ     10000
#define SD_MAX_OPEN_FILES       2
#define SD_MUTEX_TIMEOUT_MS     2000

// Static playlist limits, allocated statically to avoid heap fragmentation
#define PLAYLIST_MAX_TRACKS     64
#define PLAYLIST_MAX_NAME_LEN   96
#define PLAYLIST_MAX_PATH_LEN   128

// Supported PCM WAV sample rates (PCM5102A min 8 kHz, target audio max 48 kHz)
#define WAV_MIN_SAMPLE_RATE_HZ  8000
#define WAV_MAX_SAMPLE_RATE_HZ  48000

// Hardware I2S & GDMA ring buffer configuration (32-bit stereo: 8 bytes/frame, max 511 frames/desc)
#define I2S_DEFAULT_SAMPLE_RATE 44100
#define I2S_DMA_BUFFER_COUNT    8
#define I2S_DMA_FRAME_COUNT     511

// RTOS streaming buffer pool allocated in internal DMA-capable SRAM
#define AUDIO_BUFFER_COUNT      6
#define AUDIO_BUFFER_SIZE       4096

// Software volume DSP with exponential smoothing and PAM8403 (24 dB) anti-clipping cap
#define VOLUME_DEFAULT_PERCENT  50
#define VOLUME_STEP_PERCENT     5
#define VOLUME_MAX_GAIN         0.10f
#define VOLUME_SMOOTH_ALPHA     0.002f

// FreeRTOS audio pipeline tasks and command queue configuration
#define PLAYER_EVENT_QUEUE_LEN  16
#define SD_READER_TASK_STACK    4096
#define I2S_DMA_TASK_STACK      4096
#define SD_READER_TASK_PRIORITY 5
#define I2S_DMA_TASK_PRIORITY   6

// User input (GPIO ISR & software timer debounce) configuration
#define INPUT_EVENT_QUEUE_LEN   16
#define BUTTON_DEBOUNCE_MS      15
#define BUTTON_DOUBLE_CLICK_MS  350

// SSD1306 128x64 I2C OLED display and low-priority UI task configuration
#define OLED_I2C_ADDRESS        0x3C
#define OLED_I2C_FREQ_HZ        400000
#define OLED_I2C_TIMEOUT_MS     100
#define UI_TASK_STACK           4096
#define UI_TASK_PRIORITY        2
#define UI_REFRESH_PERIOD_MS    200

#endif // AUDIO_CONFIG_H
