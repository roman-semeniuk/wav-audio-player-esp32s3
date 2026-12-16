#include "services/playlist.h"

#include <dirent.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

static bool has_wav_extension(const char *filename)
{
    const char *dot = strrchr(filename, '.');
    if (dot == NULL || dot == filename) {
        return false;
    }
    return (strcasecmp(dot, ".wav") == 0);
}

void playlist_init(playlist_t *playlist)
{
    if (playlist != NULL) {
        memset(playlist, 0, sizeof(*playlist));
    }
}

int playlist_scan(playlist_t *playlist, const char *dir_path)
{
    if (playlist == NULL || dir_path == NULL) {
        return -1;
    }

    playlist_init(playlist);

    DIR *dir = opendir(dir_path);
    if (dir == NULL) {
        return -1;
    }

    struct dirent *entry = NULL;
    while ((entry = readdir(dir)) != NULL) {
        if (playlist->count >= PLAYLIST_MAX_TRACKS) {
            break;
        }

        // Skip ".", "..", hidden dotfiles (e.g., "._track.wav"), and directories
        if (entry->d_name[0] == '.' || entry->d_type == DT_DIR) {
            continue;
        }

        if (!has_wav_extension(entry->d_name)) {
            continue;
        }

        size_t name_length = strlen(entry->d_name);
        if (name_length >= PLAYLIST_MAX_NAME_LEN) {
            continue;
        }

        playlist_track_t *track = &playlist->tracks[playlist->count];
        int written = snprintf(track->path, sizeof(track->path), "%s/%s", dir_path, entry->d_name);
        if (written < 0 || (size_t)written >= sizeof(track->path)) {
            continue;
        }

        memcpy(track->name, entry->d_name, name_length + 1U);
        playlist->count++;
    }

    closedir(dir);
    return (int)playlist->count;
}

size_t playlist_get_count(const playlist_t *playlist)
{
    return (playlist != NULL) ? playlist->count : 0U;
}

const playlist_track_t *playlist_get_track(const playlist_t *playlist, size_t index)
{
    if (playlist == NULL || index >= playlist->count) {
        return NULL;
    }
    return &playlist->tracks[index];
}

const playlist_track_t *playlist_get_current(const playlist_t *playlist)
{
    if (playlist == NULL || playlist->count == 0U) {
        return NULL;
    }
    return &playlist->tracks[playlist->current_index];
}

const playlist_track_t *playlist_next(playlist_t *playlist)
{
    if (playlist == NULL || playlist->count == 0U) {
        return NULL;
    }
    playlist->current_index = (playlist->current_index + 1U) % playlist->count;
    return &playlist->tracks[playlist->current_index];
}

const playlist_track_t *playlist_prev(playlist_t *playlist)
{
    if (playlist == NULL || playlist->count == 0U) {
        return NULL;
    }
    if (playlist->current_index == 0U) {
        playlist->current_index = playlist->count - 1U;
    } else {
        playlist->current_index--;
    }
    return &playlist->tracks[playlist->current_index];
}
