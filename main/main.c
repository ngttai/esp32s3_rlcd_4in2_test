/**
 * @file main.c
 * @brief ESP32-S3-RLCD-4.2 Display Test Entry Point
 *
 * Select which test suite to run by setting TEST_MODE:
 *
 *   TEST_MODE 0 — ST7305 panel API test      (esp_lcd_st7305 driver, SPI transfer via esp_lcd_st7305_refresh)
 *   TEST_MODE 1 — Graphics API test          (esp_lcd_st7305_gfx direct-SPI graphics layer)
 *   TEST_MODE 2 — AVI playback test          (MJPEG 128×128 via gfx path)
 *   TEST_MODE 3 — AVI playback panel test    (MJPEG 128×128 via esp_lcd_panel)
 *   TEST_MODE 4 — LVGL v9 panel test         (esp_lcd_panel + LVGL v9 + esp_lvgl_adapter)
 *   TEST_MODE 5 — LVGL v9 port panel test    (esp_lcd_panel + LVGL v9 + esp_lvgl_port)
 */

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

/* ── Select test mode ────────────────────────────────────────────────────── */
#define TEST_MODE 4   /* 0 = panel API | 1 = gfx | 2 = AVI gfx | 3 = AVI panel | 4 = LVGL(adpt) | 5 = LVGL(port) */
/* ────────────────────────────────────────────────────────────────────────── */

#if (TEST_MODE == 0)
#include "test_st7305.h"
#elif (TEST_MODE == 1)
#include "test_st7305_gfx.h"
#elif (TEST_MODE == 2)
#include "test_st7305_avi.h"
#define TEST_AVI_PATH "/sdcard/video/Hello.avi"
#elif (TEST_MODE == 3)
#include "test_st7305_avi_panel.h"
#define TEST_AVI_PATH "/sdcard/video/Hello.avi"
#elif (TEST_MODE == 4)
#include "test_st7305_lvgl.h"
#elif (TEST_MODE == 5)
#include "test_st7305_lvgl_port.h"
#else
#error "Invalid TEST_MODE. Valid values: 0 (panel API), 1 (gfx), 2 (AVI gfx), 3 (AVI panel), 4 (LVGL adapter), 5 (LVGL port)"
#endif

static const char *TAG = "APP_MAIN";

void app_main(void)
{
#if (TEST_MODE == 0)
    ESP_LOGI(TAG, "=== ST7305 Panel API Test ===");
    test_st7305_run_all_tests();

#elif (TEST_MODE == 1)
    ESP_LOGI(TAG, "=== ST7305 Graphics API Test ===");
    test_st7305_gfx_run_all();

#elif (TEST_MODE == 2)
    ESP_LOGI(TAG, "=== ST7305 AVI Playback Test: %s ===", TEST_AVI_PATH);
    esp_err_t ret = test_st7305_avi_run(TEST_AVI_PATH);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "AVI test failed: %s", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "AVI test completed");
    }

#elif (TEST_MODE == 3)
    ESP_LOGI(TAG, "=== ST7305 AVI Panel Playback Test: %s ===", TEST_AVI_PATH);
    esp_err_t ret = test_st7305_avi_panel_run(TEST_AVI_PATH);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "AVI panel test failed: %s", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "AVI panel test completed");
    }

#elif (TEST_MODE == 4)
    ESP_LOGI(TAG, "=== ST7305 LVGL v9 Panel Test ===");
    esp_err_t ret = test_st7305_lvgl_run();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "LVGL panel test failed: %s", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "LVGL panel test completed");
    }

#elif (TEST_MODE == 5)
    ESP_LOGI(TAG, "=== ST7305 LVGL v9 Port Panel Test ===");
    esp_err_t ret = test_st7305_lvgl_port_run();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "LVGL port panel test failed: %s", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "LVGL port panel test completed");
    }
#endif

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}


