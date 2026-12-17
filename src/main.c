#include <stdio.h>

#include "app/player_fsm.h"
#include "app/rtos_tasks.h"
#include "drivers/audio_dac.h"
#include "drivers/oled_display.h"
#include "drivers/sd_storage.h"
#include "drivers/user_input.h"

static void report_fatal_error(const char *oled_line, const char *console_message)
{
    printf("Error: %s\n", console_message);
    user_input_set_led(STATUS_LED_RED);

    oled_display_clear();
    oled_display_draw_line(1, "   [ PLAYER ERROR ]  ");
    oled_display_draw_line(3, oled_line);
    oled_display_draw_line(5, "Check hardware / SD  ");
    oled_display_flush();
}

void app_main(void)
{
    if (!user_input_init()) {
        printf("Error: GPIO input initialization failed\n");
        return;
    }

    if (!oled_display_init()) {
        printf("Warning: OLED display not detected on I2C\n");
    }

    if (!sd_storage_init()) {
        report_fatal_error("MicroSD mount failed", "MicroSD initialization failed");
        return;
    }

    if (!audio_dac_init()) {
        report_fatal_error("I2S DAC init failed", "I2S DAC initialization failed");
        return;
    }

    if (!player_fsm_init()) {
        report_fatal_error("No WAV files on SD", "No WAV files found on MicroSD");
        return;
    }

    if (!rtos_tasks_start()) {
        report_fatal_error("RTOS / DMA init err", "Failed to start RTOS audio pipeline");
        return;
    }

    printf("Audio player started\n");
}
