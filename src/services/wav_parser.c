#include "services/wav_parser.h"
#include "config/audio_config.h"

#include <string.h>

#define WAV_FORMAT_PCM  1U

// Binary RIFF/WAVE header structures (little-endian, matching ESP32-S3)
typedef struct __attribute__((packed)) {
    char     riff_id[4];
    uint32_t file_size;
    char     wave_id[4];
} wav_riff_header_t;

typedef struct __attribute__((packed)) {
    char     id[4];
    uint32_t size;
} wav_chunk_header_t;

typedef struct __attribute__((packed)) {
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
} wav_fmt_chunk_t;

bool wav_parse_header(FILE *file, wav_info_t *out_info)
{
    if (file == NULL || out_info == NULL) {
        return false;
    }

    memset(out_info, 0, sizeof(*out_info));

    if (fseek(file, 0, SEEK_SET) != 0) {
        return false;
    }

    // Verify top-level RIFF/WAVE container
    wav_riff_header_t riff_header;
    if (fread(&riff_header, sizeof(riff_header), 1, file) != 1) {
        return false;
    }
    if (memcmp(riff_header.riff_id, "RIFF", 4) != 0 ||
        memcmp(riff_header.wave_id, "WAVE", 4) != 0) {
        return false;
    }

    // Walk sub-chunks by 4-byte ID instead of assuming a fixed 44-byte header
    bool found_fmt = false;
    bool found_data = false;
    wav_fmt_chunk_t fmt_chunk = {0};
    wav_chunk_header_t chunk_header;

    while (fread(&chunk_header, sizeof(chunk_header), 1, file) == 1) {
        if (memcmp(chunk_header.id, "fmt ", 4) == 0) {
            if (chunk_header.size < sizeof(fmt_chunk)) {
                return false;
            }
            if (fread(&fmt_chunk, sizeof(fmt_chunk), 1, file) != 1) {
                return false;
            }

            // Skip any extra fmt extension bytes + RIFF 16-bit word-alignment pad byte
            uint32_t skip_bytes = (chunk_header.size - (uint32_t)sizeof(fmt_chunk)) + (chunk_header.size & 1U);
            if (skip_bytes > 0 && fseek(file, (long)skip_bytes, SEEK_CUR) != 0) {
                return false;
            }
            found_fmt = true;
        } else if (memcmp(chunk_header.id, "data", 4) == 0) {
            if (!found_fmt || chunk_header.size == 0) {
                return false;
            }
            long position = ftell(file);
            if (position < 0) {
                return false;
            }
            out_info->data_offset = (uint32_t)position;
            out_info->data_size   = chunk_header.size;
            found_data = true;
            break;
        } else {
            // Skip auxiliary chunks (LIST, INFO, JUNK, id3, etc.) + odd-size pad byte
            uint32_t skip_bytes = chunk_header.size + (chunk_header.size & 1U);
            if (fseek(file, (long)skip_bytes, SEEK_CUR) != 0) {
                return false;
            }
        }
    }

    if (!found_fmt || !found_data) {
        return false;
    }

    // Accept only 16-bit Linear PCM, mono or stereo, within supported sample rates
    if (fmt_chunk.audio_format != WAV_FORMAT_PCM ||
        (fmt_chunk.num_channels != 1U && fmt_chunk.num_channels != 2U) ||
        fmt_chunk.bits_per_sample != 16U ||
        fmt_chunk.sample_rate < WAV_MIN_SAMPLE_RATE_HZ ||
        fmt_chunk.sample_rate > WAV_MAX_SAMPLE_RATE_HZ) {
        return false;
    }

    out_info->num_channels    = fmt_chunk.num_channels;
    out_info->sample_rate     = fmt_chunk.sample_rate;
    out_info->bits_per_sample = fmt_chunk.bits_per_sample;
    out_info->block_align     = (uint16_t)(fmt_chunk.num_channels * (fmt_chunk.bits_per_sample / 8U));
    out_info->byte_rate       = fmt_chunk.sample_rate * out_info->block_align;
    out_info->duration_sec    = out_info->data_size / out_info->byte_rate;

    return true;
}

bool wav_parse_file(const char *filepath, wav_info_t *out_info)
{
    if (filepath == NULL || out_info == NULL) {
        return false;
    }

    FILE *file = fopen(filepath, "rb");
    if (file == NULL) {
        return false;
    }

    bool is_valid = wav_parse_header(file, out_info);
    fclose(file);
    return is_valid;
}
