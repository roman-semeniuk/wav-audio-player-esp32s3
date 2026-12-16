#ifndef PLAYLIST_H
#define PLAYLIST_H

#include <stddef.h>
#include "config/audio_config.h"

/**
 * @brief Metadata entry for a single discovered WAV file in the playlist.
 */
typedef struct {
    char name[PLAYLIST_MAX_NAME_LEN];   // Display filename
    char path[PLAYLIST_MAX_PATH_LEN];   // Full VFS path (e.g., "/sdcard/song.wav")
} playlist_track_t;

/**
 * @brief Static circular playlist container.
 */
typedef struct {
    playlist_track_t tracks[PLAYLIST_MAX_TRACKS];
    size_t count;
    size_t current_index;
} playlist_t;

/**
 * @brief Reset playlist state to empty.
 *
 * @param playlist Playlist instance to clear.
 */
void playlist_init(playlist_t *playlist);

/**
 * @brief Scan a mounted directory and collect valid .wav file paths.
 *
 * @param playlist Playlist instance to populate.
 * @param dir_path Directory path to scan (e.g., "/sdcard").
 * @return Number of .wav files added, or -1 if directory could not be opened.
 */
int playlist_scan(playlist_t *playlist, const char *dir_path);

/**
 * @brief Return total number of tracks in the playlist.
 *
 * @param playlist Playlist instance.
 * @return Number of stored tracks.
 */
size_t playlist_get_count(const playlist_t *playlist);

/**
 * @brief Retrieve track entry by zero-based index.
 *
 * @param playlist Playlist instance.
 * @param index    Zero-based track index.
 * @return Pointer to track entry, or NULL if out of range.
 */
const playlist_track_t *playlist_get_track(const playlist_t *playlist, size_t index);

/**
 * @brief Retrieve currently selected track.
 *
 * @param playlist Playlist instance.
 * @return Pointer to current track entry, or NULL if playlist is empty.
 */
const playlist_track_t *playlist_get_current(const playlist_t *playlist);

/**
 * @brief Advance to the next track (wraps around to 0).
 *
 * @param playlist Playlist instance.
 * @return Pointer to the newly selected track, or NULL if playlist is empty.
 */
const playlist_track_t *playlist_next(playlist_t *playlist);

/**
 * @brief Step back to the previous track (wraps around to last track).
 *
 * @param playlist Playlist instance.
 * @return Pointer to the newly selected track, or NULL if playlist is empty.
 */
const playlist_track_t *playlist_prev(playlist_t *playlist);

#endif // PLAYLIST_H
