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

#endif // AUDIO_CONFIG_H
