/**
 * @file test_st7305.h
 * @brief ST7305 LCD Driver Internal API Test Header
 */

#ifndef TEST_ST7305_H
#define TEST_ST7305_H

#include "esp_lcd_panel_ops.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Run all ST7305 internal API tests
 * 
 * This function runs a comprehensive test suite for the ST7305 LCD driver,
 * testing all internal API functions including:
 * - Panel reset
 * - Panel initialization
 * - Display on/off
 * - Draw bitmap operations
 * - Color inversion
 * - Mirror operations (X, Y, and both)
 * - Swap XY (rotation)
 * - Gap setting
 * 
 * The tests provide visual feedback on the display and log results to console.
 */
void test_st7305_run_all_tests(void);

/**
 * @brief Test drawing bitmaps and flushing to the LCD hardware
 *
 * Renders a series of 1bpp patterns into a CPU-side framebuffer, converts
 * each via esp_lcd_panel_draw_bitmap(), then calls esp_lcd_st7305_refresh()
 * to flush to the display via SPI.
 *
 * ST7305 is a monochrome display using 1 bit per pixel.
 * Each byte contains 8 pixels: MSB is leftmost pixel.
 * For this test setup with inversion OFF, 1 appears black and 0 appears white.
 */
void test_draw_bitmap(esp_lcd_panel_handle_t panel);

#ifdef __cplusplus
}
#endif

#endif /* TEST_ST7305_H */
