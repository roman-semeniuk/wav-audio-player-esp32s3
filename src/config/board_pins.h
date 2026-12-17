#ifndef BOARD_PINS_H
#define BOARD_PINS_H

#include "soc/gpio_num.h"

// MicroSD-module SPI bus
#define PIN_SD_CS       GPIO_NUM_6
#define PIN_SD_MOSI     GPIO_NUM_7
#define PIN_SD_SCK      GPIO_NUM_15
#define PIN_SD_MISO     GPIO_NUM_16

// DAC PCM5102 I2S bus
#define PIN_DAC_BCLK    GPIO_NUM_48
#define PIN_DAC_DOUT    GPIO_NUM_47
#define PIN_DAC_LCK     GPIO_NUM_21

// OLED SSD1306 I2C bus
#define PIN_OLED_SCL    GPIO_NUM_17
#define PIN_OLED_SDA    GPIO_NUM_18

// Encoder KY-040 pins
#define PIN_ENC_CLK     GPIO_NUM_11
#define PIN_ENC_DT      GPIO_NUM_12
#define PIN_ENC_SW      GPIO_NUM_13

// Play/pause button pin
#define PIN_PP_SW       GPIO_NUM_14

// Indication LEDs pins
#define PIN_LED_GREEN   GPIO_NUM_8
#define PIN_LED_YELLOW  GPIO_NUM_9
#define PIN_LED_RED     GPIO_NUM_10

#endif // BOARD_PINS_H
