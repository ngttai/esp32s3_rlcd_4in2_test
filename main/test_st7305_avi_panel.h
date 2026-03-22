/**
 * @file test_st7305_avi_panel.h
 * @brief AVI video player test using esp_lcd_panel + esp_lcd_st7305_refresh
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Play one AVI file from SD card on the ST7305 using the panel API.
 *
 * Frames are decoded to grayscale, converted to a 1bpp row-major framebuffer,
 * then pushed through esp_lcd_panel_draw_bitmap() + esp_lcd_st7305_refresh().
 *
 * @param avi_path  Full VFS path to the AVI file.
 * @return ESP_OK on success, error code otherwise.
 */
esp_err_t test_st7305_avi_panel_run(const char *avi_path);

#ifdef __cplusplus
}
#endif