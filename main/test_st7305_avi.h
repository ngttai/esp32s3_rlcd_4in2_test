/**
 * @file test_st7305_avi.h
 * @brief AVI video player test for ST7305 monochrome display
 *
 * Reads an AVI file (MJPEG video) from SD card into PSRAM, then plays it
 * back on the ST7305 1bpp display with TinyJPEG decode + grayscale
 * threshold. Playback uses the AVI data already buffered into PSRAM, so the
 * SD card is unmounted before LCD playback starts.
 *
 * Wiring (Waveshare ESP32-S3-RLCD-4.2):
 *   SD  CLK  → GPIO 38
 *   SD  CMD  → GPIO 21
 *   SD  D0   → GPIO 39
 *   LCD SCK  → GPIO 11
 *   LCD MOSI → GPIO 12
 *   LCD CS   → GPIO 40
 *   LCD DC   → GPIO 5
 *   LCD RST  → GPIO 41
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Play one AVI file from SD card on the ST7305 display.
 *
 * @param avi_path  Full VFS path to the AVI file (e.g. "/sdcard/test.avi").
 *                  The file must fit in PSRAM (8 MB available).
 * @return ESP_OK on success, error code otherwise.
 */
esp_err_t test_st7305_avi_run(const char *avi_path);

#ifdef __cplusplus
}
#endif
