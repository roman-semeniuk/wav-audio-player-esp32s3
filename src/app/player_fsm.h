#ifndef PLAYER_FSM_H
#define PLAYER_FSM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "config/audio_config.h"

/**
 * @brief High-level operating states of the audio player.
 */
typedef enum {
    PLAYER_STATE_IDLE = 0,
    PLAYER_STATE_PLAYING,
    PLAYER_STATE_PAUSED,
    PLAYER_STATE_ERROR
} player_state_t;

/**
 * @brief Control and playback events processed by the state machine.
 */
typedef enum {
    PLAYER_EVENT_PLAY_PAUSE = 0,
    PLAYER_EVENT_NEXT_TRACK,
    PLAYER_EVENT_PREV_TRACK,
    PLAYER_EVENT_TRACK_FINISHED,
    PLAYER_EVENT_VOLUME_UP,
    PLAYER_EVENT_VOLUME_DOWN,
    PLAYER_EVENT_ERROR
} player_event_t;

/**
 * @brief Thread-safe snapshot of player state for UI display and diagnostics.
 */
typedef struct {
    player_state_t state;
    size_t track_index;
    size_t total_tracks;
    char track_name[PLAYLIST_MAX_NAME_LEN];
    uint32_t elapsed_sec;
    uint32_t duration_sec;
    uint8_t volume_percent;
} player_status_t;

/**
 * @brief Initialize state machine, event queue, and scan MicroSD playlist.
 *
 * Transitions automatically to PLAYER_STATE_PLAYING on the first track if
 * valid .wav files are found, or PLAYER_STATE_ERROR otherwise.
 *
 * @return true if playlist initialized with at least one track, false on error.
 */
bool player_fsm_init(void);

/**
 * @brief Enqueue a control or playback event for the state machine.
 *
 * @param event Event identifier to post.
 * @return true if event was queued, false if queue is full or uninitialized.
 */
bool player_fsm_send_event(player_event_t event);

/**
 * @brief Wait for and process one pending event from the event queue.
 *
 * @param timeout_ms Maximum time to wait for an event in milliseconds.
 * @return true if an event was processed, false on timeout.
 */
bool player_fsm_process_events(uint32_t timeout_ms);

/**
 * @brief Get current operating state of the player.
 *
 * @return Current player_state_t value.
 */
player_state_t player_fsm_get_state(void);

/**
 * @brief Get monotonic track revision counter (incremented on every track switch).
 *
 * Used by streaming tasks to detect track changes and discard stale audio buffers.
 *
 * @return Current track revision number.
 */
uint32_t player_fsm_get_track_revision(void);

/**
 * @brief Copy full VFS path and revision of the currently selected track.
 *
 * @param out_path     Destination buffer for full file path.
 * @param path_size    Size of destination buffer in bytes.
 * @param out_revision Pointer to receive matching track revision number.
 * @return true if active track path copied, false if playlist is empty.
 */
bool player_fsm_get_active_track(char *out_path, size_t path_size, uint32_t *out_revision);

/**
 * @brief Update total duration (in seconds) of the currently playing track.
 *
 * @param duration_sec Parsed WAV track duration in seconds.
 */
void player_fsm_set_track_duration(uint32_t duration_sec);

/**
 * @brief Update elapsed playback position (in seconds) of the active track.
 *
 * @param elapsed_sec Elapsed playback time in seconds.
 */
void player_fsm_set_elapsed_sec(uint32_t elapsed_sec);

/**
 * @brief Retrieve a consistent snapshot of all player fields for UI rendering.
 *
 * @param out_status Destination structure to populate.
 */
void player_fsm_get_status(player_status_t *out_status);

#endif // PLAYER_FSM_H
