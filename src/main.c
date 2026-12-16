#include <stdio.h>

#include "config/audio_config.h"
#include "drivers/sd_storage.h"
#include "services/playlist.h"
#include "services/wav_parser.h"

static playlist_t playlist;

void app_main(void)
{
    if (!sd_storage_init()) {
        printf("SD init failed\n");
        return;
    }

    int found = playlist_scan(&playlist, SD_MOUNT_POINT);
    if (found <= 0) {
        printf("No WAV files found\n");
        return;
    }

    printf("Found %d WAV file(s):\n", found);

    for (int i = 0; i < found; i++) {
        const playlist_track_t *track = playlist_get_track(&playlist, i);
        wav_info_t info;

        if (wav_parse_file(track->path, &info)) {
            printf("%d. %s - %lu Hz, %u-bit, %u ch, %lu s\n",
                   i + 1,
                   track->name,
                   info.sample_rate,
                   info.bits_per_sample,
                   info.num_channels,
                   info.duration_sec);
        } else {
            printf("%d. %s - invalid or unsupported WAV\n",
                   i + 1,
                   track->name);
        }
    }
}
