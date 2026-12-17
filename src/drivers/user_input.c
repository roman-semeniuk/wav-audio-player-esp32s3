#include "drivers/user_input.h"

#include "config/audio_config.h"
#include "config/board_pins.h"

#include "driver/gpio.h"
#include "esp_attr.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/timers.h"

typedef struct {
    gpio_num_t pin;
    user_input_event_t single_click_event;
    user_input_event_t double_click_event;
    TimerHandle_t debounce_timer;
    TimerHandle_t click_timer;
    volatile bool debouncing;
    bool is_pressed;
    uint8_t click_count;
} debounced_button_t;

static QueueHandle_t input_queue = NULL;

// Quadrature state tracking between idle detents (CLK = 1, DT = 1)
static volatile int8_t encoder_direction = 0;
static volatile bool encoder_midpoint_reached = false;

static debounced_button_t buttons[] = {
    {
        .pin = PIN_PP_SW,
        .single_click_event = USER_INPUT_PLAY_PAUSE,
        .double_click_event = USER_INPUT_NONE,
    },
    {
        .pin = PIN_ENC_SW,
        .single_click_event = USER_INPUT_NEXT_TRACK,
        .double_click_event = USER_INPUT_PREV_TRACK,
    },
};

#define BUTTON_COUNT  (sizeof(buttons) / sizeof(buttons[0]))

static void IRAM_ATTR encoder_isr_handler(void *arg)
{
    (void)arg;

    int clk = gpio_get_level(PIN_ENC_CLK);
    int dt  = gpio_get_level(PIN_ENC_DT);

    if (clk == 0 && dt == 1 && encoder_direction == 0) {
        // CLK falling edge first: clockwise rotation started
        encoder_direction = 1;
    } else if (clk == 1 && dt == 0 && encoder_direction == 0) {
        // DT falling edge first: counter-clockwise rotation started
        encoder_direction = -1;
    } else if (clk == 0 && dt == 0 && encoder_direction != 0) {
        // Both pins LOW confirms shaft reached step midpoint
        encoder_midpoint_reached = true;
    } else if (clk == 1 && dt == 1) {
        // Returned to idle detent: emit event if full step completed
        if (encoder_midpoint_reached && input_queue != NULL) {
            user_input_event_t event = (encoder_direction > 0)
                                       ? USER_INPUT_VOLUME_UP
                                       : USER_INPUT_VOLUME_DOWN;
            BaseType_t higher_priority_woken = pdFALSE;
            xQueueSendFromISR(input_queue, &event, &higher_priority_woken);
            if (higher_priority_woken == pdTRUE) {
                portYIELD_FROM_ISR();
            }
        }
        encoder_direction = 0;
        encoder_midpoint_reached = false;
    }
}

static void IRAM_ATTR button_isr_handler(void *arg)
{
    debounced_button_t *button = (debounced_button_t *)arg;

    // Start one-shot debounce timer once per edge burst to preserve short presses
    if (!button->debouncing && button->debounce_timer != NULL) {
        button->debouncing = true;
        BaseType_t higher_priority_woken = pdFALSE;
        xTimerStartFromISR(button->debounce_timer, &higher_priority_woken);
        if (higher_priority_woken == pdTRUE) {
            portYIELD_FROM_ISR();
        }
    }
}

static void button_debounce_callback(TimerHandle_t timer)
{
    debounced_button_t *button = (debounced_button_t *)pvTimerGetTimerID(timer);
    button->debouncing = false;

    bool active_low = (gpio_get_level(button->pin) == 0);

    if (active_low && !button->is_pressed) {
        button->is_pressed = true;

        if (button->double_click_event == USER_INPUT_NONE) {
            if (input_queue != NULL) {
                xQueueSend(input_queue, &button->single_click_event, 0);
            }
        } else {
            button->click_count++;
            if (button->click_count == 1) {
                xTimerStart(button->click_timer, 0);
            } else {
                xTimerStop(button->click_timer, 0);
                button->click_count = 0;
                if (input_queue != NULL) {
                    xQueueSend(input_queue, &button->double_click_event, 0);
                }
            }
        }
    } else if (!active_low) {
        button->is_pressed = false;
    }
}

static void button_click_timeout_callback(TimerHandle_t timer)
{
    debounced_button_t *button = (debounced_button_t *)pvTimerGetTimerID(timer);
    if (button->click_count == 1) {
        button->click_count = 0;
        if (input_queue != NULL) {
            xQueueSend(input_queue, &button->single_click_event, 0);
        }
    }
}

bool user_input_init(void)
{
    if (input_queue != NULL) {
        return true;
    }

    // Configure 3 status LEDs as push-pull outputs (initially OFF)
    gpio_config_t led_config = {
        .pin_bit_mask = (1ULL << PIN_LED_GREEN) |
                        (1ULL << PIN_LED_YELLOW) |
                        (1ULL << PIN_LED_RED),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    if (gpio_config(&led_config) != ESP_OK) {
        return false;
    }
    user_input_set_led(STATUS_LED_OFF);

    uint64_t input_pin_mask = (1ULL << PIN_ENC_CLK) | (1ULL << PIN_ENC_DT);
    for (size_t i = 0; i < BUTTON_COUNT; i++) {
        input_pin_mask |= (1ULL << buttons[i].pin);
    }

    gpio_config_t input_config = {
        .pin_bit_mask = input_pin_mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    if (gpio_config(&input_config) != ESP_OK) {
        return false;
    }

    input_queue = xQueueCreate(INPUT_EVENT_QUEUE_LEN, sizeof(user_input_event_t));
    if (input_queue == NULL) {
        return false;
    }

    for (size_t i = 0; i < BUTTON_COUNT; i++) {
        buttons[i].debounce_timer = xTimerCreate("btn_debounce",
                                                 pdMS_TO_TICKS(BUTTON_DEBOUNCE_MS),
                                                 pdFALSE,
                                                 &buttons[i],
                                                 button_debounce_callback);
        if (buttons[i].debounce_timer == NULL) {
            return false;
        }

        if (buttons[i].double_click_event != USER_INPUT_NONE) {
            buttons[i].click_timer = xTimerCreate("btn_click",
                                                  pdMS_TO_TICKS(BUTTON_DOUBLE_CLICK_MS),
                                                  pdFALSE,
                                                  &buttons[i],
                                                  button_click_timeout_callback);
            if (buttons[i].click_timer == NULL) {
                return false;
            }
        }
    }

    if (gpio_install_isr_service(0) != ESP_OK) {
        return false;
    }

    gpio_isr_handler_add(PIN_ENC_CLK, encoder_isr_handler, NULL);
    gpio_isr_handler_add(PIN_ENC_DT, encoder_isr_handler, NULL);
    for (size_t i = 0; i < BUTTON_COUNT; i++) {
        gpio_isr_handler_add(buttons[i].pin, button_isr_handler, &buttons[i]);
    }

    return true;
}

bool user_input_poll_event(user_input_event_t *out_event, uint32_t timeout_ms)
{
    if (input_queue == NULL || out_event == NULL) {
        return false;
    }
    return (xQueueReceive(input_queue, out_event, pdMS_TO_TICKS(timeout_ms)) == pdTRUE);
}

void user_input_set_led(status_led_t active_led)
{
    gpio_set_level(PIN_LED_GREEN,  (active_led == STATUS_LED_GREEN)  ? 1 : 0);
    gpio_set_level(PIN_LED_YELLOW, (active_led == STATUS_LED_YELLOW) ? 1 : 0);
    gpio_set_level(PIN_LED_RED,    (active_led == STATUS_LED_RED)    ? 1 : 0);
}
