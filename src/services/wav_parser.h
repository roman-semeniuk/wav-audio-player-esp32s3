#ifndef WAV_PARSER_H
#define WAV_PARSER_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/**
 * @brief Extracted PCM stream parameters and payload location inside a WAV file.
 */
typedef struct {
    uint16_t num_channels;      // 1 = Mono, 2 = Stereo
    uint32_t sample_rate;       // Sampling rate in Hz (e.g., 44100, 48000)
    uint32_t byte_rate;         // Bytes per second (sample_rate * block_align)
    uint16_t block_align;       // Bytes per sample frame (num_channels * bits_per_sample / 8)
    uint16_t bits_per_sample;   // Bit depth per sample (16-bit supported)
    uint32_t data_offset;       // Byte offset in file where raw PCM samples begin
    uint32_t data_size;         // Size of raw PCM payload in bytes
    uint32_t duration_sec;      // Total playback duration in whole seconds
} wav_info_t;

/**
 * @brief Parse WAV header by walking RIFF sub-chunks ("fmt ", "data").
 *
 * Skips metadata chunks (LIST, INFO, JUNK, etc.) and leaves the file cursor
 * positioned at the start of the "data" PCM payload on success.
 *
 * @param file     Open binary FILE pointer ("rb").
 * @param out_info Destination struct for parsed stream metadata.
 * @return true if valid supported 16-bit PCM WAV, false otherwise.
 */
bool wav_parse_header(FILE *file, wav_info_t *out_info);

/**
 * @brief Open a WAV file by path, parse and validate its header, then close it.
 *
 * @param filepath Full VFS path to the WAV file (e.g., "/sdcard/track.wav").
 * @param out_info Destination struct for parsed stream metadata.
 * @return true if valid supported 16-bit PCM WAV, false otherwise.
 */
bool wav_parse_file(const char *filepath, wav_info_t *out_info);

#endif // WAV_PARSER_H
