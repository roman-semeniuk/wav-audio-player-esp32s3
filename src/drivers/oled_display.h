#ifndef OLED_DISPLAY_H
#define OLED_DISPLAY_H

#include <stdbool.h>
#include <stdint.h>

// Text grid dimensions on 128x64 SSD1306 using 5x7 font (6x8 cell per character)
#define OLED_TEXT_ROWS  8
#define OLED_TEXT_COLS  21

/**
 * @brief Initialize I2C0 master bus and configure the 0.96" SSD1306 128x64 OLED.
 *
 * @return true if I2C bus and SSD1306 controller responded and initialized, false on error.
 */
bool oled_display_init(void);

/**
 * @brief Clear the internal 1024-byte display framebuffer to black.
 */
void oled_display_clear(void);

/**
 * @brief Render a null-terminated ASCII string onto one of the 8 text rows (0..7).
 *
 * Clears the target row before drawing and clips strings longer than OLED_TEXT_COLS.
 *
 * @param row  Zero-based text row index (0 = top row, 7 = bottom row).
 * @param text Null-terminated ASCII string to draw.
 */
void oled_display_draw_line(uint8_t row, const char *text);

/**
 * @brief Draw a 1-pixel solid horizontal line into the internal framebuffer.
 *
 * @param x     Starting X coordinate in pixels (0..127).
 * @param y     Y coordinate in pixels (0..63).
 * @param width Line length in pixels.
 */
void oled_display_draw_hline(uint8_t x, uint8_t y, uint8_t width);

/**
 * @brief Draw a filled solid rectangle into the internal framebuffer.
 *
 * @param x      Top-left X coordinate in pixels (0..127).
 * @param y      Top-left Y coordinate in pixels (0..63).
 * @param width  Rectangle width in pixels.
 * @param height Rectangle height in pixels.
 */
void oled_display_fill_rect(uint8_t x, uint8_t y, uint8_t width, uint8_t height);

/**
 * @brief Transmit the full 1024-byte framebuffer to SSD1306 GDDRAM over I2C.
 *
 * @return true if I2C transfer succeeded, false on bus error or timeout.
 */
bool oled_display_flush(void);

#endif // OLED_DISPLAY_H
