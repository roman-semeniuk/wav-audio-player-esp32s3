#include "app/rtos_tasks.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "app/player_fsm.h"
#include "config/audio_config.h"
#include "drivers/audio_dac.h"
#include "drivers/oled_display.h"
#include "drivers/sd_storage.h"
#include "drivers/user_input.h"
#include "services/volume_dsp.h"
#include "services/wav_parser.h"

#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

// Maximum sample frames per chunk (4096 bytes / 4 bytes per 16-bit stereo frame = 1024)
#define MAX_FRAMES_PER_BUFFER  (AUDIO_BUFFER_SIZE / 4)

typedef struct {
    int16_t *pcm16_data;
    size_t frame_count;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t num_channels;
    uint32_t track_revision;
    bool is_end_of_track;
} audio_buffer_t;

static audio_buffer_t buffer_pool[AUDIO_BUFFER_COUNT];
static int32_t *stereo32_dma_buffer = NULL;
static QueueHandle_t free_buffer_queue = NULL;
static QueueHandle_t filled_buffer_queue = NULL;

static void close_track_file(FILE **file_ptr)
{
    if (*file_ptr != NULL) {
        if (sd_storage_lock(SD_MUTEX_TIMEOUT_MS)) {
            fclose(*file_ptr);
            sd_storage_unlock();
        }
        *file_ptr = NULL;
    }
}

// Core 0 task: reads raw FAT32 PCM clusters from SD into free DMA SRAM buffers
static void sd_reader_task(void *arg)
{
    (void)arg;

    FILE *wav_file = NULL;
    wav_info_t wav_info = {0};
    char track_path[PLAYLIST_MAX_PATH_LEN];
    uint32_t active_revision = 0;
    uint32_t bytes_remaining = 0;
    uint32_t invalid_track_streak = 0;
    bool end_of_track_queued = false;

    while (1) {
        player_state_t state = player_fsm_get_state();
        if (state == PLAYER_STATE_ERROR || state == PLAYER_STATE_IDLE) {
            close_track_file(&wav_file);
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }

        if (state == PLAYER_STATE_PAUSED) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        // Detect track switch or initial track start via revision counter
        uint32_t target_revision = player_fsm_get_track_revision();
        if (target_revision != active_revision) {
            close_track_file(&wav_file);

            if (!player_fsm_get_active_track(track_path, sizeof(track_path), &active_revision)) {
                vTaskDelay(pdMS_TO_TICKS(50));
                continue;
            }

            bool header_valid = false;
            bool sd_accessible = true;
            if (sd_storage_lock(SD_MUTEX_TIMEOUT_MS)) {
                wav_file = fopen(track_path, "rb");
                if (wav_file != NULL) {
                    header_valid = wav_parse_header(wav_file, &wav_info);
                    if (!header_valid) {
                        fclose(wav_file);
                        wav_file = NULL;
                    }
                } else {
                    sd_accessible = sd_storage_is_accessible();
                }
                sd_storage_unlock();
            }

            if (!sd_accessible) {
                printf("Error: MicroSD card removed or unreadable\n");
                player_fsm_send_event(PLAYER_EVENT_ERROR);
                vTaskDelay(pdMS_TO_TICKS(50));
                continue;
            }

            if (!header_valid) {
                printf("Skipping unsupported WAV: %s\n", track_path);
                invalid_track_streak++;
                player_status_t status;
                player_fsm_get_status(&status);
                if (status.total_tracks == 0 || invalid_track_streak >= status.total_tracks) {
                    player_fsm_send_event(PLAYER_EVENT_ERROR);
                } else {
                    player_fsm_send_event(PLAYER_EVENT_NEXT_TRACK);
                }
                vTaskDelay(pdMS_TO_TICKS(20));
                continue;
            }

            invalid_track_streak = 0;
            bytes_remaining = wav_info.data_size;
            end_of_track_queued = false;
            player_fsm_set_track_duration(wav_info.duration_sec);

            printf("Playing: %s (%lu Hz, %u ch, %lu s)\n",
                   track_path,
                   wav_info.sample_rate,
                   wav_info.num_channels,
                   wav_info.duration_sec);
        }

        if (wav_file == NULL || end_of_track_queued) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }

        audio_buffer_t *buffer = NULL;
        if (xQueueReceive(free_buffer_queue, &buffer, pdMS_TO_TICKS(50)) != pdTRUE) {
            continue;
        }

        size_t max_chunk_bytes = MAX_FRAMES_PER_BUFFER * wav_info.block_align;
        size_t bytes_to_read = (bytes_remaining < max_chunk_bytes) ? bytes_remaining : max_chunk_bytes;
        bytes_to_read -= (bytes_to_read % wav_info.block_align);

        size_t bytes_read = 0;
        if (bytes_to_read > 0 && sd_storage_lock(SD_MUTEX_TIMEOUT_MS)) {
            bytes_read = fread(buffer->pcm16_data, 1, bytes_to_read, wav_file);
            sd_storage_unlock();
        }

        size_t frames_read = bytes_read / wav_info.block_align;
        size_t valid_bytes = frames_read * wav_info.block_align;

        // Unexpected 0-byte read before end of data chunk indicates SD card I/O failure
        if (frames_read == 0 && bytes_remaining > 0) {
            printf("Error: MicroSD read failure\n");
            xQueueSend(free_buffer_queue, &buffer, portMAX_DELAY);
            close_track_file(&wav_file);
            player_fsm_send_event(PLAYER_EVENT_ERROR);
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }

        if (valid_bytes >= bytes_remaining) {
            bytes_remaining = 0;
            buffer->is_end_of_track = true;
            end_of_track_queued = true;
            close_track_file(&wav_file);
        } else {
            bytes_remaining -= (uint32_t)valid_bytes;
            buffer->is_end_of_track = (bytes_remaining < wav_info.block_align);
            if (buffer->is_end_of_track) {
                end_of_track_queued = true;
                close_track_file(&wav_file);
            }
        }

        buffer->frame_count = frames_read;
        buffer->sample_rate = wav_info.sample_rate;
        buffer->byte_rate = wav_info.byte_rate;
        buffer->num_channels = wav_info.num_channels;
        buffer->track_revision = active_revision;

        xQueueSend(filled_buffer_queue, &buffer, portMAX_DELAY);
    }
}

// Core 1 task: dequeues PCM buffers, applies exponential volume DSP, and feeds I2S GDMA
static void i2s_dma_task(void *arg)
{
    (void)arg;

    uint32_t active_revision = 0;
    uint64_t played_bytes = 0;
    uint32_t last_reported_sec = 0;

    while (1) {
        // Keep I2S BCLK running continuously during pause; auto_clear_after_cb outputs silence
        // and prevents >50 us LOW latch pulses on GPIO 48 (onboard WS2812B RGB LED)
        if (player_fsm_get_state() != PLAYER_STATE_PLAYING) {
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        audio_buffer_t *buffer = NULL;
        if (xQueueReceive(filled_buffer_queue, &buffer, pdMS_TO_TICKS(50)) != pdTRUE) {
            continue;
        }

        // Instantly recycle queued buffers belonging to a previous skipped track
        uint32_t current_revision = player_fsm_get_track_revision();
        if (buffer->track_revision != current_revision) {
            xQueueSend(free_buffer_queue, &buffer, portMAX_DELAY);
            continue;
        }

        if (active_revision != current_revision) {
            active_revision = current_revision;
            played_bytes = 0;
            last_reported_sec = 0;
            audio_dac_set_sample_rate(buffer->sample_rate);
        }

        if (buffer->frame_count > 0) {
            volume_dsp_process(buffer->pcm16_data,
                               stereo32_dma_buffer,
                               buffer->frame_count,
                               buffer->num_channels);

            size_t output_bytes = buffer->frame_count * 2 * sizeof(int32_t);
            audio_dac_write(stereo32_dma_buffer, output_bytes, 1000);

            uint32_t input_frame_bytes = buffer->num_channels * sizeof(int16_t);
            played_bytes += (uint64_t)buffer->frame_count * input_frame_bytes;

            if (buffer->byte_rate > 0) {
                uint32_t elapsed_sec = (uint32_t)(played_bytes / buffer->byte_rate);
                if (elapsed_sec != last_reported_sec) {
                    last_reported_sec = elapsed_sec;
                    player_fsm_set_elapsed_sec(elapsed_sec);
                }
            }
        }

        bool reached_end = buffer->is_end_of_track;
        uint32_t finished_revision = buffer->track_revision;

        xQueueSend(free_buffer_queue, &buffer, portMAX_DELAY);

        if (reached_end && finished_revision == player_fsm_get_track_revision()) {
            player_fsm_send_event(PLAYER_EVENT_TRACK_FINISHED);
        }
    }
}

static void sync_status_led(player_state_t state)
{
    static player_state_t last_state = PLAYER_STATE_IDLE;
    static bool initialized = false;

    if (initialized && state == last_state) {
        return;
    }

    initialized = true;
    last_state = state;

    if (state == PLAYER_STATE_PLAYING) {
        user_input_set_led(STATUS_LED_GREEN);
    } else if (state == PLAYER_STATE_ERROR) {
        user_input_set_led(STATUS_LED_RED);
    } else {
        user_input_set_led(STATUS_LED_YELLOW);
    }
}

static void forward_user_input(user_input_event_t input_event)
{
    switch (input_event) {
        case USER_INPUT_PLAY_PAUSE:
            player_fsm_send_event(PLAYER_EVENT_PLAY_PAUSE);
            break;
        case USER_INPUT_NEXT_TRACK:
            player_fsm_send_event(PLAYER_EVENT_NEXT_TRACK);
            break;
        case USER_INPUT_PREV_TRACK:
            player_fsm_send_event(PLAYER_EVENT_PREV_TRACK);
            break;
        case USER_INPUT_VOLUME_UP:
            player_fsm_send_event(PLAYER_EVENT_VOLUME_UP);
            break;
        case USER_INPUT_VOLUME_DOWN:
            player_fsm_send_event(PLAYER_EVENT_VOLUME_DOWN);
            break;
        default:
            break;
    }
}

static void build_player_ui(const player_status_t *status)
{
    oled_display_clear();

    if (status->state == PLAYER_STATE_ERROR) {
        oled_display_draw_line(1, "   [ PLAYER ERROR ]  ");
        oled_display_draw_line(3, "No playable WAV files");
        oled_display_draw_line(4, "Check FAT32 MicroSD  ");
        oled_display_flush();
        return;
    }

    char line[32];

    // Row 0 + divider line at y=10: Playback state and [current/total] track counter
    const char *state_text = (status->state == PLAYER_STATE_PLAYING) ? "PLAYING" : "PAUSED";
    unsigned track_num = (unsigned)((status->track_index + 1) % 100);
    unsigned track_total = (unsigned)(status->total_tracks % 100);
    snprintf(line, sizeof(line), "%-13s [%02u/%02u]", state_text, track_num, track_total);
    oled_display_draw_line(0, line);
    oled_display_draw_hline(0, 10, 128);

    // Row 2 & 3: Track filename (without .wav extension), wrapped across 2 lines
    char clean_title[PLAYLIST_MAX_NAME_LEN];
    strncpy(clean_title, status->track_name, sizeof(clean_title) - 1);
    clean_title[sizeof(clean_title) - 1] = '\0';

    char *dot = strrchr(clean_title, '.');
    if (dot != NULL) {
        *dot = '\0';
    }

    oled_display_draw_line(2, clean_title);
    if (strlen(clean_title) > OLED_TEXT_COLS) {
        oled_display_draw_line(3, &clean_title[OLED_TEXT_COLS]);
    }

    // Row 4: Elapsed and total track time (MM:SS / MM:SS)
    uint32_t elapsed_min = (status->elapsed_sec / 60) % 100;
    uint32_t elapsed_sec = status->elapsed_sec % 60;
    uint32_t total_min   = (status->duration_sec / 60) % 100;
    uint32_t total_sec   = status->duration_sec % 60;
    snprintf(line, sizeof(line), "Time:   %02lu:%02lu / %02lu:%02lu",
             elapsed_min, elapsed_sec, total_min, total_sec);
    oled_display_draw_line(4, line);

    // Row 5 (y=44..50): Solid progress rail with moving vertical cursor
    oled_display_draw_hline(0, 47, 128);
    oled_display_fill_rect(0, 45, 1, 5);
    oled_display_fill_rect(127, 45, 1, 5);

    uint8_t cursor_x = 0;
    if (status->duration_sec > 0) {
        uint32_t scaled_x = (status->elapsed_sec * 125U) / status->duration_sec;
        cursor_x = (scaled_x > 125U) ? 125U : (uint8_t)scaled_x;
    }
    oled_display_fill_rect(cursor_x, 44, 3, 7);

    // Row 7 (y=56..63): Volume percentage + 20 discrete 5% step blocks
    snprintf(line, sizeof(line), "V:%3u%%", status->volume_percent);
    oled_display_draw_line(7, line);

    uint8_t active_steps = status->volume_percent / VOLUME_STEP_PERCENT;
    uint8_t total_steps = 100 / VOLUME_STEP_PERCENT;
    for (uint8_t i = 0; i < total_steps; i++) {
        uint8_t block_x = (uint8_t)(44 + i * 4);
        if (i < active_steps) {
            oled_display_fill_rect(block_x, 57, 3, 6);
        } else {
            oled_display_fill_rect(block_x, 62, 3, 1);
        }
    }

    oled_display_flush();
}

static void render_oled_status(void)
{
    static player_status_t last_status;
    static bool has_rendered = false;

    player_status_t status;
    player_fsm_get_status(&status);

    // Skip I2C burst transfer when display content is unchanged (e.g., while paused)
    if (has_rendered && memcmp(&status, &last_status, sizeof(status)) == 0) {
        return;
    }

    last_status = status;
    has_rendered = true;
    build_player_ui(&status);
}

// Core 0 low-priority task: processes input events, updates FSM, LEDs, and I2C OLED
static void ui_task(void *arg)
{
    (void)arg;

    const uint32_t poll_slice_ms = 20;
    const uint32_t ticks_per_refresh = UI_REFRESH_PERIOD_MS / poll_slice_ms;
    uint32_t tick_counter = ticks_per_refresh;

    sync_status_led(player_fsm_get_state());
    render_oled_status();

    while (1) {
        user_input_event_t input_event = USER_INPUT_NONE;
        bool had_input = user_input_poll_event(&input_event, poll_slice_ms);
        if (had_input) {
            forward_user_input(input_event);
        }

        bool state_changed = false;
        while (player_fsm_process_events(0)) {
            state_changed = true;
        }

        sync_status_led(player_fsm_get_state());

        if (had_input) {
            if (input_event == USER_INPUT_VOLUME_UP || input_event == USER_INPUT_VOLUME_DOWN) {
                printf("Volume: %u%%\n", volume_dsp_get_percent());
            } else if (input_event == USER_INPUT_PLAY_PAUSE) {
                printf("State: %s\n",
                       (player_fsm_get_state() == PLAYER_STATE_PAUSED) ? "PAUSED" : "PLAYING");
            }
        }

        tick_counter++;
        if (had_input || state_changed || tick_counter >= ticks_per_refresh) {
            tick_counter = 0;
            render_oled_status();
        }
    }
}

bool rtos_tasks_start(void)
{
    free_buffer_queue = xQueueCreate(AUDIO_BUFFER_COUNT, sizeof(audio_buffer_t *));
    filled_buffer_queue = xQueueCreate(AUDIO_BUFFER_COUNT, sizeof(audio_buffer_t *));
    if (free_buffer_queue == NULL || filled_buffer_queue == NULL) {
        return false;
    }

    // Allocate all streaming buffers strictly in internal DMA-capable SRAM
    size_t stereo32_bytes = MAX_FRAMES_PER_BUFFER * 2 * sizeof(int32_t);
    stereo32_dma_buffer = (int32_t *)heap_caps_malloc(stereo32_bytes, MALLOC_CAP_DMA);
    if (stereo32_dma_buffer == NULL) {
        return false;
    }

    for (size_t i = 0; i < AUDIO_BUFFER_COUNT; i++) {
        buffer_pool[i].pcm16_data = (int16_t *)heap_caps_malloc(AUDIO_BUFFER_SIZE, MALLOC_CAP_DMA);
        if (buffer_pool[i].pcm16_data == NULL) {
            return false;
        }
        audio_buffer_t *buffer_ptr = &buffer_pool[i];
        xQueueSend(free_buffer_queue, &buffer_ptr, 0);
    }

    // Pin SD reader & UI to Core 0, and real-time I2S DSP/DMA writer to Core 1
    BaseType_t sd_ok = xTaskCreatePinnedToCore(sd_reader_task,
                                               "sd_reader_task",
                                               SD_READER_TASK_STACK,
                                               NULL,
                                               SD_READER_TASK_PRIORITY,
                                               NULL,
                                               0);

    BaseType_t i2s_ok = xTaskCreatePinnedToCore(i2s_dma_task,
                                                "i2s_dma_task",
                                                I2S_DMA_TASK_STACK,
                                                NULL,
                                                I2S_DMA_TASK_PRIORITY,
                                                NULL,
                                                1);

    BaseType_t ui_ok = xTaskCreatePinnedToCore(ui_task,
                                               "ui_task",
                                               UI_TASK_STACK,
                                               NULL,
                                               UI_TASK_PRIORITY,
                                               NULL,
                                               0);

    return (sd_ok == pdPASS && i2s_ok == pdPASS && ui_ok == pdPASS);
}
