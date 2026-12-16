#include "app/player_fsm.h"

#include <string.h>

#include "drivers/audio_dac.h"
#include "services/playlist.h"
#include "services/volume_dsp.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

static playlist_t playlist;
static SemaphoreHandle_t state_mutex = NULL;
static QueueHandle_t event_queue = NULL;

static volatile player_state_t current_state = PLAYER_STATE_IDLE;
static volatile uint32_t track_revision = 0;
static uint32_t current_duration_sec = 0;
static uint32_t current_elapsed_sec = 0;

static void select_adjacent_track(bool forward)
{
    xSemaphoreTake(state_mutex, portMAX_DELAY);

    if (forward) {
        playlist_next(&playlist);
    } else {
        playlist_prev(&playlist);
    }

    current_elapsed_sec = 0;
    current_duration_sec = 0;
    track_revision++;

    if (current_state == PLAYER_STATE_PAUSED || current_state == PLAYER_STATE_IDLE) {
        audio_dac_resume();
        current_state = PLAYER_STATE_PLAYING;
    }

    xSemaphoreGive(state_mutex);
}

bool player_fsm_init(void)
{
    if (state_mutex == NULL) {
        state_mutex = xSemaphoreCreateMutex();
        if (state_mutex == NULL) {
            current_state = PLAYER_STATE_ERROR;
            return false;
        }
    }

    if (event_queue == NULL) {
        event_queue = xQueueCreate(PLAYER_EVENT_QUEUE_LEN, sizeof(player_event_t));
        if (event_queue == NULL) {
            current_state = PLAYER_STATE_ERROR;
            return false;
        }
    }

    volume_dsp_init();

    int found = playlist_scan(&playlist, SD_MOUNT_POINT);
    if (found <= 0) {
        current_state = PLAYER_STATE_ERROR;
        return false;
    }

    current_elapsed_sec = 0;
    current_duration_sec = 0;
    track_revision = 1;
    current_state = PLAYER_STATE_PLAYING;
    return true;
}

bool player_fsm_send_event(player_event_t event)
{
    if (event_queue == NULL) {
        return false;
    }
    return (xQueueSend(event_queue, &event, 0) == pdTRUE);
}

bool player_fsm_process_events(uint32_t timeout_ms)
{
    if (event_queue == NULL) {
        return false;
    }

    player_event_t event;
    if (xQueueReceive(event_queue, &event, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        return false;
    }

    switch (event) {
        case PLAYER_EVENT_PLAY_PAUSE:
            xSemaphoreTake(state_mutex, portMAX_DELAY);
            if (current_state == PLAYER_STATE_PLAYING) {
                audio_dac_pause();
                current_state = PLAYER_STATE_PAUSED;
            } else if (current_state == PLAYER_STATE_PAUSED) {
                audio_dac_resume();
                current_state = PLAYER_STATE_PLAYING;
            }
            xSemaphoreGive(state_mutex);
            break;

        case PLAYER_EVENT_NEXT_TRACK:
        case PLAYER_EVENT_TRACK_FINISHED:
            if (current_state != PLAYER_STATE_ERROR) {
                select_adjacent_track(true);
            }
            break;

        case PLAYER_EVENT_PREV_TRACK:
            if (current_state != PLAYER_STATE_ERROR) {
                select_adjacent_track(false);
            }
            break;

        case PLAYER_EVENT_VOLUME_UP:
            volume_dsp_set_percent((int)volume_dsp_get_percent() + VOLUME_STEP_PERCENT);
            break;

        case PLAYER_EVENT_VOLUME_DOWN:
            volume_dsp_set_percent((int)volume_dsp_get_percent() - VOLUME_STEP_PERCENT);
            break;

        case PLAYER_EVENT_ERROR:
            xSemaphoreTake(state_mutex, portMAX_DELAY);
            audio_dac_pause();
            current_state = PLAYER_STATE_ERROR;
            xSemaphoreGive(state_mutex);
            break;

        default:
            break;
    }

    return true;
}

player_state_t player_fsm_get_state(void)
{
    return current_state;
}

uint32_t player_fsm_get_track_revision(void)
{
    return track_revision;
}

bool player_fsm_get_active_track(char *out_path, size_t path_size, uint32_t *out_revision)
{
    if (out_path == NULL || path_size == 0 || state_mutex == NULL) {
        return false;
    }

    bool ok = false;
    xSemaphoreTake(state_mutex, portMAX_DELAY);

    const playlist_track_t *track = playlist_get_current(&playlist);
    if (track != NULL) {
        strncpy(out_path, track->path, path_size - 1);
        out_path[path_size - 1] = '\0';
        if (out_revision != NULL) {
            *out_revision = track_revision;
        }
        ok = true;
    }

    xSemaphoreGive(state_mutex);
    return ok;
}

void player_fsm_set_track_duration(uint32_t duration_sec)
{
    if (state_mutex == NULL) {
        return;
    }
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    current_duration_sec = duration_sec;
    xSemaphoreGive(state_mutex);
}

void player_fsm_set_elapsed_sec(uint32_t elapsed_sec)
{
    if (state_mutex == NULL) {
        return;
    }
    xSemaphoreTake(state_mutex, portMAX_DELAY);
    current_elapsed_sec = elapsed_sec;
    xSemaphoreGive(state_mutex);
}

void player_fsm_get_status(player_status_t *out_status)
{
    if (out_status == NULL || state_mutex == NULL) {
        return;
    }

    memset(out_status, 0, sizeof(*out_status));

    xSemaphoreTake(state_mutex, portMAX_DELAY);

    out_status->state = current_state;
    out_status->track_index = playlist.current_index;
    out_status->total_tracks = playlist.count;
    out_status->elapsed_sec = current_elapsed_sec;
    out_status->duration_sec = current_duration_sec;
    out_status->volume_percent = volume_dsp_get_percent();

    const playlist_track_t *track = playlist_get_current(&playlist);
    if (track != NULL) {
        strncpy(out_status->track_name, track->name, sizeof(out_status->track_name) - 1);
    }

    xSemaphoreGive(state_mutex);
}
