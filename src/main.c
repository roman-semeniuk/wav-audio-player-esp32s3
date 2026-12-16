#include <stdio.h>

#include "app/player_fsm.h"
#include "app/rtos_tasks.h"
#include "drivers/audio_dac.h"
#include "drivers/sd_storage.h"
#include "drivers/user_input.h"
#include "services/volume_dsp.h"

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

void app_main(void)
{
    if (!user_input_init()) {
        printf("Error: GPIO input initialization failed\n");
        return;
    }

    if (!sd_storage_init()) {
        printf("Error: MicroSD initialization failed\n");
        user_input_set_led(STATUS_LED_RED);
        return;
    }

    if (!audio_dac_init()) {
        printf("Error: I2S DAC initialization failed\n");
        user_input_set_led(STATUS_LED_RED);
        return;
    }

    if (!player_fsm_init()) {
        printf("Error: No WAV files found on MicroSD\n");
        user_input_set_led(STATUS_LED_RED);
        return;
    }

    if (!rtos_tasks_start()) {
        printf("Error: Failed to allocate DMA buffers or start RTOS tasks\n");
        user_input_set_led(STATUS_LED_RED);
        return;
    }

    sync_status_led(player_fsm_get_state());
    printf("Audio player started (Volume: %u%%)\n", volume_dsp_get_percent());

    while (1) {
        user_input_event_t input_event = USER_INPUT_NONE;
        bool had_input = user_input_poll_event(&input_event, 10);
        if (had_input) {
            forward_user_input(input_event);
        }

        while (player_fsm_process_events(0)) {
            // Process all queued state transitions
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
    }
}
