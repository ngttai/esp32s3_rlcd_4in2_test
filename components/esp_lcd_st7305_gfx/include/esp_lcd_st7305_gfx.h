/*
 * SPDX-FileCopyrightText: 2024-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
/**
 * @file
 * @brief ESP LCD: ST7305 Graphics Functions
 *
 * Provides high-level graphics drawing functions for ST7305 reflective LCD display.
 * Inspired by Adafruit GFX but optimized for monochrome 1bpp displays.
 */

#pragma once

#include <stdbool.h>
#include "driver/spi_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    spi_host_device_t spi_host;
    int sclk_io_num;
    int mosi_io_num;
    int cs_io_num;
    int dc_io_num;
    int rst_io_num;
    int pclk_hz;
    int spi_mode;
    uint16_t width;
    uint16_t height;
} st7305_gfx_io_config_t;

/**
 * @brief Graphics context for ST7305 LCD
 */
typedef struct {
    spi_device_handle_t spi;
    spi_host_device_t spi_host;
    int dc_gpio_num;
    int rst_gpio_num;
    bool owns_spi_bus;
    uint16_t width;
    uint16_t height;
    uint16_t panel_width;
    uint16_t panel_height;
    uint8_t *framebuffer;
    size_t framebuffer_size;
    uint8_t rotation;
    bool inverted;
} st7305_gfx_t;

esp_err_t st7305_gfx_create(const st7305_gfx_io_config_t *io_config, st7305_gfx_t *gfx);
void st7305_gfx_destroy(st7305_gfx_t *gfx);
esp_err_t st7305_gfx_refresh(st7305_gfx_t *gfx);
esp_err_t st7305_gfx_set_rotation(st7305_gfx_t *gfx, uint8_t rotation);
uint8_t st7305_gfx_get_rotation(const st7305_gfx_t *gfx);
esp_err_t st7305_gfx_set_invert(st7305_gfx_t *gfx, bool invert);
bool st7305_gfx_get_invert(const st7305_gfx_t *gfx);
void st7305_gfx_clear(st7305_gfx_t *gfx);
void st7305_gfx_fill(st7305_gfx_t *gfx);
void st7305_gfx_draw_pixel(st7305_gfx_t *gfx, uint16_t x, uint16_t y, uint8_t color);
uint8_t st7305_gfx_get_pixel(st7305_gfx_t *gfx, uint16_t x, uint16_t y);
void st7305_gfx_draw_hline(st7305_gfx_t *gfx, uint16_t x_start, uint16_t y,
                           uint16_t length, uint8_t color);
void st7305_gfx_draw_vline(st7305_gfx_t *gfx, uint16_t x, uint16_t y_start,
                           uint16_t length, uint8_t color);
void st7305_gfx_draw_line(st7305_gfx_t *gfx, uint16_t x0, uint16_t y0,
                          uint16_t x1, uint16_t y1, uint8_t color);
void st7305_gfx_draw_rect(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                          uint16_t width, uint16_t height, uint8_t color);
void st7305_gfx_draw_filled_rect(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                                 uint16_t width, uint16_t height, uint8_t color);
void st7305_gfx_draw_circle(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                            uint16_t radius, uint8_t color);
void st7305_gfx_draw_filled_circle(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                                   uint16_t radius, uint8_t color);
void st7305_gfx_draw_bitmap(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                            uint16_t bitmap_width, uint16_t bitmap_height,
                            const uint8_t *bitmap, uint8_t color);
void st7305_gfx_fill_pattern(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                             uint16_t width, uint16_t height, uint8_t pattern);

#ifdef __cplusplus
}
#endif
