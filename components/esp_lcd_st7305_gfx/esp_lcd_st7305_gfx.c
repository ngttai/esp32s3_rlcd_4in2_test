/*
 * SPDX-FileCopyrightText: 2024-2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_st7305_gfx.h"

static const char *TAG = "st7305_gfx";

#define ST7305_CMD_SLPIN  0x10
#define ST7305_CMD_SLPOUT 0x11
#define ST7305_CMD_INVOFF 0x20
#define ST7305_CMD_INVON  0x21
#define ST7305_CMD_DISPOFF 0x28
#define ST7305_CMD_DISPON 0x29
#define ST7305_CMD_CASET  0x2A
#define ST7305_CMD_RASET  0x2B
#define ST7305_CMD_RAMWR  0x2C

static void st7305_gfx_update_viewport(st7305_gfx_t *gfx)
{
    if ((gfx->rotation & 0x01) == 0) {
        gfx->width = gfx->panel_width;
        gfx->height = gfx->panel_height;
    } else {
        gfx->width = gfx->panel_height;
        gfx->height = gfx->panel_width;
    }
}

static bool st7305_gfx_map_pixel(const st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                                 uint16_t *mapped_x, uint16_t *mapped_y)
{
    if (gfx == NULL || mapped_x == NULL || mapped_y == NULL) {
        return false;
    }
    if (x >= gfx->width || y >= gfx->height) {
        return false;
    }

    switch (gfx->rotation & 0x03) {
        case 0:
            *mapped_x = x;
            *mapped_y = y;
            break;
        case 1:
            *mapped_x = gfx->panel_width - 1 - y;
            *mapped_y = x;
            break;
        case 2:
            *mapped_x = gfx->panel_width - 1 - x;
            *mapped_y = gfx->panel_height - 1 - y;
            break;
        case 3:
            *mapped_x = y;
            *mapped_y = gfx->panel_height - 1 - x;
            break;
        default:
            return false;
    }

    return true;
}

static void st7305_gfx_write_raw_pixel(st7305_gfx_t *gfx, uint16_t x, uint16_t y, uint8_t color)
{
    uint32_t pixel_idx = y * gfx->panel_width + x;
    uint32_t byte_idx = pixel_idx / 8;
    uint8_t bit_idx = 7 - (pixel_idx % 8);

    if (color) {
        gfx->framebuffer[byte_idx] |= (1 << bit_idx);
    } else {
        gfx->framebuffer[byte_idx] &= ~(1 << bit_idx);
    }
}

static uint8_t st7305_gfx_read_raw_pixel(const st7305_gfx_t *gfx, uint16_t x, uint16_t y)
{
    uint32_t pixel_idx = y * gfx->panel_width + x;
    uint32_t byte_idx = pixel_idx / 8;
    uint8_t bit_idx = 7 - (pixel_idx % 8);

    return (gfx->framebuffer[byte_idx] >> bit_idx) & 1;
}

static esp_err_t st7305_gfx_tx(st7305_gfx_t *gfx, bool is_data, const void *data, size_t data_len)
{
    spi_transaction_t t = {0};

    if (data_len == 0) {
        return ESP_OK;
    }

    gpio_set_level(gfx->dc_gpio_num, is_data ? 1 : 0);
    t.length = data_len * 8;
    t.tx_buffer = data;
    return spi_device_transmit(gfx->spi, &t);
}

static esp_err_t st7305_gfx_tx_cmd(st7305_gfx_t *gfx, uint8_t cmd)
{
    return st7305_gfx_tx(gfx, false, &cmd, 1);
}

static esp_err_t st7305_gfx_tx_param(st7305_gfx_t *gfx, uint8_t cmd, const void *data, size_t data_len)
{
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_cmd(gfx, cmd), TAG, "cmd 0x%02X failed", cmd);
    return st7305_gfx_tx(gfx, true, data, data_len);
}

static void st7305_gfx_hw_reset(st7305_gfx_t *gfx)
{
    if (gfx->rst_gpio_num < 0) {
        return;
    }

    gpio_set_level(gfx->rst_gpio_num, 1);
    vTaskDelay(pdMS_TO_TICKS(50));
    gpio_set_level(gfx->rst_gpio_num, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(gfx->rst_gpio_num, 1);
    vTaskDelay(pdMS_TO_TICKS(50));
}

static esp_err_t st7305_gfx_panel_init(st7305_gfx_t *gfx)
{
    static const uint8_t d6[] = {0x17, 0x02};
    static const uint8_t d1[] = {0x01};
    static const uint8_t c0[] = {0x11, 0x04};
    static const uint8_t c1[] = {0x41, 0x41, 0x41, 0x41};
    static const uint8_t c2[] = {0x19, 0x19, 0x19, 0x19};
    static const uint8_t c4[] = {0x41, 0x41, 0x41, 0x41};
    static const uint8_t c5[] = {0x19, 0x19, 0x19, 0x19};
    static const uint8_t d8[] = {0xA6, 0xE9};
    static const uint8_t b2[] = {0x05};
    static const uint8_t b3[] = {0xE5, 0xF6, 0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45};
    static const uint8_t b4[] = {0x05, 0x46, 0x77, 0x77, 0x77, 0x77, 0x76, 0x45};
    static const uint8_t c62[] = {0x32, 0x03, 0x1F};
    static const uint8_t b7[] = {0x13};
    static const uint8_t b0[] = {0x64};
    static const uint8_t c9[] = {0x00};
    static const uint8_t madctl[] = {0x48};
    static const uint8_t colmod[] = {0x11};
    static const uint8_t b9[] = {0x20};
    static const uint8_t b8[] = {0x29};
    static const uint8_t caset[] = {0x12, 0x2A};
    static const uint8_t raset[] = {0x00, 0xC7};
    static const uint8_t teon[] = {0x00};
    static const uint8_t d0[] = {0xFF};

    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xD6, d6, sizeof(d6)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xD1, d1, sizeof(d1)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xC0, c0, sizeof(c0)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xC1, c1, sizeof(c1)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xC2, c2, sizeof(c2)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xC4, c4, sizeof(c4)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xC5, c5, sizeof(c5)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xD8, d8, sizeof(d8)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xB2, b2, sizeof(b2)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xB3, b3, sizeof(b3)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xB4, b4, sizeof(b4)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0x62, c62, sizeof(c62)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xB7, b7, sizeof(b7)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xB0, b0, sizeof(b0)), TAG, "init failed");

    ESP_RETURN_ON_ERROR(st7305_gfx_tx_cmd(gfx, ST7305_CMD_SLPOUT), TAG, "sleep out failed");
    vTaskDelay(pdMS_TO_TICKS(200));

    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xC9, c9, sizeof(c9)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0x36, madctl, sizeof(madctl)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0x3A, colmod, sizeof(colmod)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xB9, b9, sizeof(b9)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xB8, b8, sizeof(b8)), TAG, "init failed");

    ESP_RETURN_ON_ERROR(st7305_gfx_tx_cmd(gfx, ST7305_CMD_INVOFF), TAG, "invert off failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, ST7305_CMD_CASET, caset, sizeof(caset)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, ST7305_CMD_RASET, raset, sizeof(raset)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0x35, teon, sizeof(teon)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_param(gfx, 0xD0, d0, sizeof(d0)), TAG, "init failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_cmd(gfx, 0x38), TAG, "idle off failed");
    ESP_RETURN_ON_ERROR(st7305_gfx_tx_cmd(gfx, ST7305_CMD_DISPON), TAG, "display on failed");

    return ESP_OK;
}

esp_err_t st7305_gfx_create(const st7305_gfx_io_config_t *io_config, st7305_gfx_t *gfx)
{
    esp_err_t ret;
    spi_bus_config_t buscfg = {0};
    spi_device_interface_config_t devcfg = {0};

    ESP_RETURN_ON_FALSE(io_config && gfx, ESP_ERR_INVALID_ARG, TAG, "invalid argument");

    memset(gfx, 0, sizeof(*gfx));

    gfx->spi_host = io_config->spi_host;
    gfx->dc_gpio_num = io_config->dc_io_num;
    gfx->rst_gpio_num = io_config->rst_io_num;
    gfx->panel_width = io_config->width;
    gfx->panel_height = io_config->height;
    gfx->rotation = 0;
    gfx->inverted = false;

    st7305_gfx_update_viewport(gfx);

    gpio_config_t dc_conf = {
        .pin_bit_mask = (1ULL << io_config->dc_io_num),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&dc_conf), TAG, "configure DC failed");

    if (io_config->rst_io_num >= 0) {
        gpio_config_t rst_conf = {
            .pin_bit_mask = (1ULL << io_config->rst_io_num),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_RETURN_ON_ERROR(gpio_config(&rst_conf), TAG, "configure RST failed");
    }

    buscfg.sclk_io_num = io_config->sclk_io_num;
    buscfg.mosi_io_num = io_config->mosi_io_num;
    buscfg.miso_io_num = -1;
    buscfg.quadwp_io_num = -1;
    buscfg.quadhd_io_num = -1;
    buscfg.max_transfer_sz = (io_config->width * io_config->height) / 8;

    devcfg.clock_speed_hz = io_config->pclk_hz;
    devcfg.mode = io_config->spi_mode;
    devcfg.spics_io_num = io_config->cs_io_num;
    devcfg.queue_size = 10;

    /* Prefer attaching to an already initialized bus (e.g. BSP has claimed SPI2).
     * Initialize the bus only when no SPI bus exists yet. */
    ret = spi_bus_add_device(io_config->spi_host, &devcfg, &gfx->spi);
    if (ret == ESP_OK) {
        gfx->owns_spi_bus = false;
    } else if (ret == ESP_ERR_INVALID_STATE) {
        ret = spi_bus_initialize(io_config->spi_host, &buscfg, SPI_DMA_CH_AUTO);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "spi_bus_initialize failed: %s", esp_err_to_name(ret));
            return ret;
        }
        gfx->owns_spi_bus = true;
        ESP_GOTO_ON_ERROR(spi_bus_add_device(io_config->spi_host, &devcfg, &gfx->spi), err, TAG, "add SPI device failed");
    } else {
        ESP_LOGE(TAG, "spi_bus_add_device failed: %s", esp_err_to_name(ret));
        return ret;
    }

    gfx->framebuffer_size = (io_config->width * io_config->height + 7) / 8;
    gfx->framebuffer = heap_caps_malloc(gfx->framebuffer_size, MALLOC_CAP_DMA);
    ESP_GOTO_ON_FALSE(gfx->framebuffer, ESP_ERR_NO_MEM, err, TAG, "no mem for framebuffer");
    memset(gfx->framebuffer, 0x00, gfx->framebuffer_size);

    st7305_gfx_hw_reset(gfx);
    ESP_GOTO_ON_ERROR(st7305_gfx_panel_init(gfx), err, TAG, "panel init failed");

    ESP_LOGI(TAG, "Direct SPI ST7305 initialized: %dx%d", gfx->panel_width, gfx->panel_height);
    return ESP_OK;

err:
    st7305_gfx_destroy(gfx);
    return ret;
}

void st7305_gfx_destroy(st7305_gfx_t *gfx)
{
    if (gfx == NULL) {
        return;
    }

    if (gfx->spi) {
        st7305_gfx_tx_cmd(gfx, ST7305_CMD_DISPOFF);
        st7305_gfx_tx_cmd(gfx, ST7305_CMD_SLPIN);
        spi_bus_remove_device(gfx->spi);
        gfx->spi = NULL;
    }

    if (gfx->owns_spi_bus) {
        spi_bus_free(gfx->spi_host);
        gfx->owns_spi_bus = false;
    }

    if (gfx->framebuffer) {
        free(gfx->framebuffer);
        gfx->framebuffer = NULL;
    }
}

esp_err_t st7305_gfx_refresh(st7305_gfx_t *gfx)
{
    size_t disp_size;
    uint8_t *disp_buffer;

    ESP_RETURN_ON_FALSE(gfx && gfx->spi && gfx->framebuffer, ESP_ERR_INVALID_ARG, TAG, "invalid graphics context");

    if (gfx->panel_width == 400) {
        disp_size = (gfx->panel_width / 2) * (gfx->panel_height / 4);
    } else {
        disp_size = (gfx->panel_width / 4) * (gfx->panel_height / 2);
    }

    disp_buffer = heap_caps_calloc(1, disp_size, MALLOC_CAP_DMA);
    ESP_RETURN_ON_FALSE(disp_buffer, ESP_ERR_NO_MEM, TAG, "alloc display buffer failed");

    if (gfx->panel_width == 400) {
        uint16_t h4 = gfx->panel_height >> 2;
        for (uint16_t y = 0; y < gfx->panel_height; y++) {
            uint16_t display_y = gfx->panel_height - 1 - y;
            uint16_t block_y = display_y >> 2;
            uint8_t local_y = display_y & 0x03;
            for (uint16_t x = 0; x < gfx->panel_width; x++) {
                if (st7305_gfx_read_raw_pixel(gfx, x, y)) {
                    uint16_t byte_x = x >> 1;
                    uint8_t local_x = x & 0x01;
                    uint32_t index = byte_x * h4 + block_y;
                    uint8_t bit = 7 - ((local_y << 1) | local_x);
                    disp_buffer[index] |= (1 << bit);
                }
            }
        }
    } else {
        uint16_t w4 = gfx->panel_width >> 2;
        for (uint16_t y = 0; y < gfx->panel_height; y++) {
            uint16_t byte_y = y >> 1;
            uint8_t local_y = y & 0x01;
            for (uint16_t x = 0; x < gfx->panel_width; x++) {
                if (st7305_gfx_read_raw_pixel(gfx, x, y)) {
                    uint16_t byte_x = x >> 2;
                    uint8_t local_x = x & 0x03;
                    uint32_t index = byte_y * w4 + byte_x;
                    uint8_t bit = 7 - ((local_x << 1) | local_y);
                    disp_buffer[index] |= (1 << bit);
                }
            }
        }
    }

    uint8_t caset[] = {0x12, 0x2A};
    uint8_t raset[] = {0x00, 0xC7};

    esp_err_t ret = st7305_gfx_tx_param(gfx, ST7305_CMD_CASET, caset, sizeof(caset));
    if (ret == ESP_OK) {
        ret = st7305_gfx_tx_param(gfx, ST7305_CMD_RASET, raset, sizeof(raset));
    }
    if (ret == ESP_OK) {
        ret = st7305_gfx_tx_param(gfx, ST7305_CMD_RAMWR, disp_buffer, disp_size);
    }

    free(disp_buffer);
    return ret;
}

esp_err_t st7305_gfx_set_rotation(st7305_gfx_t *gfx, uint8_t rotation)
{
    ESP_RETURN_ON_FALSE(gfx != NULL, ESP_ERR_INVALID_ARG, TAG, "invalid graphics context");

    gfx->rotation = rotation & 0x03;
    st7305_gfx_update_viewport(gfx);
    return ESP_OK;
}

uint8_t st7305_gfx_get_rotation(const st7305_gfx_t *gfx)
{
    if (gfx == NULL) {
        return 0;
    }
    return gfx->rotation;
}

esp_err_t st7305_gfx_set_invert(st7305_gfx_t *gfx, bool invert)
{
    ESP_RETURN_ON_FALSE(gfx && gfx->spi, ESP_ERR_INVALID_ARG, TAG, "invalid graphics context");

    ESP_RETURN_ON_ERROR(st7305_gfx_tx_cmd(gfx, invert ? ST7305_CMD_INVON : ST7305_CMD_INVOFF), TAG, "set invert failed");
    gfx->inverted = invert;
    return ESP_OK;
}

bool st7305_gfx_get_invert(const st7305_gfx_t *gfx)
{
    if (gfx == NULL) {
        return false;
    }
    return gfx->inverted;
}

void st7305_gfx_clear(st7305_gfx_t *gfx)
{
    if (gfx == NULL || gfx->framebuffer == NULL) {
        return;
    }
    memset(gfx->framebuffer, 0x00, gfx->framebuffer_size);
}

void st7305_gfx_fill(st7305_gfx_t *gfx)
{
    if (gfx == NULL || gfx->framebuffer == NULL) {
        return;
    }
    memset(gfx->framebuffer, 0xFF, gfx->framebuffer_size);
}

void st7305_gfx_draw_pixel(st7305_gfx_t *gfx, uint16_t x, uint16_t y, uint8_t color)
{
    uint16_t mapped_x = 0;
    uint16_t mapped_y = 0;

    if (gfx == NULL || gfx->framebuffer == NULL) {
        return;
    }
    if (!st7305_gfx_map_pixel(gfx, x, y, &mapped_x, &mapped_y)) {
        return;
    }

    st7305_gfx_write_raw_pixel(gfx, mapped_x, mapped_y, color);
}

uint8_t st7305_gfx_get_pixel(st7305_gfx_t *gfx, uint16_t x, uint16_t y)
{
    uint16_t mapped_x = 0;
    uint16_t mapped_y = 0;

    if (gfx == NULL || gfx->framebuffer == NULL) {
        return 0;
    }
    if (!st7305_gfx_map_pixel(gfx, x, y, &mapped_x, &mapped_y)) {
        return 0;
    }

    return st7305_gfx_read_raw_pixel(gfx, mapped_x, mapped_y);
}

void st7305_gfx_draw_hline(st7305_gfx_t *gfx, uint16_t x_start, uint16_t y,
                           uint16_t length, uint8_t color)
{
    if (gfx == NULL) {
        return;
    }
    if (y >= gfx->height || x_start >= gfx->width) {
        return;
    }

    uint16_t x_end = x_start + length;
    if (x_end > gfx->width || x_end < x_start) {
        x_end = gfx->width;
    }

    for (uint16_t x = x_start; x < x_end; x++) {
        st7305_gfx_draw_pixel(gfx, x, y, color);
    }
}

void st7305_gfx_draw_vline(st7305_gfx_t *gfx, uint16_t x, uint16_t y_start,
                           uint16_t length, uint8_t color)
{
    if (gfx == NULL) {
        return;
    }
    if (x >= gfx->width || y_start >= gfx->height) {
        return;
    }

    uint16_t y_end = y_start + length;
    if (y_end > gfx->height || y_end < y_start) {
        y_end = gfx->height;
    }

    for (uint16_t y = y_start; y < y_end; y++) {
        st7305_gfx_draw_pixel(gfx, x, y, color);
    }
}

void st7305_gfx_draw_line(st7305_gfx_t *gfx, uint16_t x0, uint16_t y0,
                          uint16_t x1, uint16_t y1, uint8_t color)
{
    if (gfx == NULL) {
        return;
    }

    int dx = (x1 > x0) ? (int)(x1 - x0) : (int)(x0 - x1);
    int dy = (y1 > y0) ? (int)(y1 - y0) : (int)(y0 - y1);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int err = dx - dy;
    int x = x0;
    int y = y0;

    while (1) {
        if ((uint16_t)x < gfx->width && (uint16_t)y < gfx->height) {
            st7305_gfx_draw_pixel(gfx, x, y, color);
        }
        if (x == (int)x1 && y == (int)y1) {
            break;
        }

        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x += sx;
        }
        if (e2 < dx) {
            err += dx;
            y += sy;
        }
    }
}

void st7305_gfx_draw_rect(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                          uint16_t width, uint16_t height, uint8_t color)
{
    if (gfx == NULL || width == 0 || height == 0) {
        return;
    }

    st7305_gfx_draw_hline(gfx, x, y, width, color);
    st7305_gfx_draw_hline(gfx, x, y + height - 1, width, color);
    st7305_gfx_draw_vline(gfx, x, y, height, color);
    st7305_gfx_draw_vline(gfx, x + width - 1, y, height, color);
}

void st7305_gfx_draw_filled_rect(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                                 uint16_t width, uint16_t height, uint8_t color)
{
    if (gfx == NULL || width == 0 || height == 0) {
        return;
    }

    uint16_t x_start = x;
    uint16_t y_start = y;
    uint16_t x_end = (x + width > gfx->width || x + width < x) ? gfx->width : (x + width);
    uint16_t y_end = (y + height > gfx->height || y + height < y) ? gfx->height : (y + height);

    for (uint16_t row = y_start; row < y_end; row++) {
        st7305_gfx_draw_hline(gfx, x_start, row, x_end - x_start, color);
    }
}

void st7305_gfx_draw_circle(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                            uint16_t radius, uint8_t color)
{
    if (gfx == NULL) {
        return;
    }

    int r = radius;
    int px = 0;
    int py = r;
    int d = 3 - 2 * r;

    while (px <= py) {
        if ((int)x + px < (int)gfx->width && (int)y + py < (int)gfx->height) st7305_gfx_draw_pixel(gfx, x + px, y + py, color);
        if ((int)x - px >= 0 && (int)y + py < (int)gfx->height) st7305_gfx_draw_pixel(gfx, x - px, y + py, color);
        if ((int)x + px < (int)gfx->width && (int)y - py >= 0) st7305_gfx_draw_pixel(gfx, x + px, y - py, color);
        if ((int)x - px >= 0 && (int)y - py >= 0) st7305_gfx_draw_pixel(gfx, x - px, y - py, color);
        if ((int)x + py < (int)gfx->width && (int)y + px < (int)gfx->height) st7305_gfx_draw_pixel(gfx, x + py, y + px, color);
        if ((int)x - py >= 0 && (int)y + px < (int)gfx->height) st7305_gfx_draw_pixel(gfx, x - py, y + px, color);
        if ((int)x + py < (int)gfx->width && (int)y - px >= 0) st7305_gfx_draw_pixel(gfx, x + py, y - px, color);
        if ((int)x - py >= 0 && (int)y - px >= 0) st7305_gfx_draw_pixel(gfx, x - py, y - px, color);

        if (d < 0) {
            d = d + 4 * px + 6;
        } else {
            d = d + 4 * (px - py) + 10;
            py--;
        }
        px++;
    }
}

void st7305_gfx_draw_filled_circle(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                                   uint16_t radius, uint8_t color)
{
    if (gfx == NULL) {
        return;
    }

    int r = radius;
    int px = 0;
    int py = r;
    int d = 3 - 2 * r;

    while (px <= py) {
        st7305_gfx_draw_hline(gfx, x - py, y + px, 2 * py, color);
        st7305_gfx_draw_hline(gfx, x - py, y - px, 2 * py, color);
        st7305_gfx_draw_hline(gfx, x - px, y + py, 2 * px, color);
        st7305_gfx_draw_hline(gfx, x - px, y - py, 2 * px, color);

        if (d < 0) {
            d = d + 4 * px + 6;
        } else {
            d = d + 4 * (px - py) + 10;
            py--;
        }
        px++;
    }
}

void st7305_gfx_draw_bitmap(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                            uint16_t bitmap_width, uint16_t bitmap_height,
                            const uint8_t *bitmap, uint8_t color)
{
    if (gfx == NULL || bitmap == NULL) {
        return;
    }

    for (uint16_t by = 0; by < bitmap_height; by++) {
        for (uint16_t bx = 0; bx < bitmap_width; bx++) {
            uint32_t pixel_idx = by * bitmap_width + bx;
            uint32_t byte_idx = pixel_idx / 8;
            uint8_t bit_idx = 7 - (pixel_idx % 8);
            uint8_t pixel_val = (bitmap[byte_idx] >> bit_idx) & 1;
            uint8_t final_color = color ? pixel_val : (1 - pixel_val);
            uint16_t disp_x = x + bx;
            uint16_t disp_y = y + by;

            if (disp_x < gfx->width && disp_y < gfx->height) {
                st7305_gfx_draw_pixel(gfx, disp_x, disp_y, final_color);
            }
        }
    }
}

void st7305_gfx_fill_pattern(st7305_gfx_t *gfx, uint16_t x, uint16_t y,
                             uint16_t width, uint16_t height, uint8_t pattern)
{
    if (gfx == NULL) {
        return;
    }

    uint16_t x_end = (x + width > gfx->width || x + width < x) ? gfx->width : (x + width);
    uint16_t y_end = (y + height > gfx->height || y + height < y) ? gfx->height : (y + height);

    for (uint16_t row = y; row < y_end; row++) {
        for (uint16_t col = x; col < x_end; col++) {
            uint8_t pixel_color;

            switch (pattern) {
                case 0:
                    pixel_color = 0;
                    break;
                case 1:
                    pixel_color = 1;
                    break;
                case 2:
                    pixel_color = ((col + row) & 1) ? 1 : 0;
                    break;
                case 3:
                    pixel_color = (col & 1) ? 1 : 0;
                    break;
                case 4:
                    pixel_color = (row & 1) ? 1 : 0;
                    break;
                default:
                    pixel_color = 0;
                    break;
            }

            st7305_gfx_draw_pixel(gfx, col, row, pixel_color);
        }
    }
}
