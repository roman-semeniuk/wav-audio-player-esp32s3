#include <stdio.h>

#include "app/player_fsm.h"
#include "app/rtos_tasks.h"
#include "drivers/audio_dac.h"
#include "drivers/sd_storage.h"

void app_main(void)
{
    if (!sd_storage_init()) {
        printf("Error: MicroSD initialization failed\n");
        return;
    }

    if (!audio_dac_init()) {
        printf("Error: I2S DAC initialization failed\n");
        return;
    }

    if (!player_fsm_init()) {
        printf("Error: No WAV files found on MicroSD\n");
        return;
    }

    if (!rtos_tasks_start()) {
        printf("Error: Failed to allocate DMA buffers or start RTOS tasks\n");
        return;
    }

    printf("Audio player started\n");

    while (1) {
        player_fsm_process_events(100);
    }
}
