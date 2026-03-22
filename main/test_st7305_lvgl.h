/**
 * @file test_st7305_lvgl.h
 * @brief ST7305 LVGL v9 panel test
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Run LVGL v9 test on ST7305 via esp_lcd_panel path.
 *
 * Initializes BSP LCD, creates an LVGL display, and renders a simple UI.
 *
 * @return ESP_OK on success, error code otherwise.
 */
esp_err_t test_st7305_lvgl_run(void);

#ifdef __cplusplus
}
#endif
