#ifndef USER_INPUT_H
#define USER_INPUT_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Debounced hardware user input events from buttons and rotary encoder.
 */
typedef enum {
    USER_INPUT_NONE = 0,
    USER_INPUT_PLAY_PAUSE,
    USER_INPUT_NEXT_TRACK,
    USER_INPUT_PREV_TRACK,
    USER_INPUT_VOLUME_UP,
    USER_INPUT_VOLUME_DOWN
} user_input_event_t;

/**
 * @brief Status indicator LED states (mutually exclusive active HIGH outputs).
 */
typedef enum {
    STATUS_LED_OFF = 0,
    STATUS_LED_GREEN,
    STATUS_LED_YELLOW,
    STATUS_LED_RED
} status_led_t;

/**
 * @brief Configure status LEDs, button/encoder GPIOs, ISRs, and debounce timers.
 *
 * @return true if GPIO interrupts, timers, and event queue initialized, false on error.
 */
bool user_input_init(void);

/**
 * @brief Wait for the next debounced user input event from the hardware queue.
 *
 * @param out_event  Destination pointer for received event type.
 * @param timeout_ms Maximum time to wait in milliseconds.
 * @return true if an event was received, false on timeout.
 */
bool user_input_poll_event(user_input_event_t *out_event, uint32_t timeout_ms);

/**
 * @brief Activate one status indication LED and turn off the remaining two.
 *
 * @param active_led Target LED to illuminate (or STATUS_LED_OFF to blank all).
 */
void user_input_set_led(status_led_t active_led);

#endif // USER_INPUT_H
