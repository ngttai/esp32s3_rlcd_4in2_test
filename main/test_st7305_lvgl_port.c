/**
 * @file test_st7305_lvgl_port.c
 * @brief LVGL v9 test using esp_lvgl_port + ST7305 panel path
 */

#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7305.h"
#include "esp_lcd_st7305_gfx.h"
#include "esp32_s3_rlcd_4in2.h"
#include "lvgl.h"
#include "esp_lvgl_port.h"
#include "test_st7305_lvgl_port.h"

static const char *TAG = "ST7305_LVGL_PORT";

#define LVGL_FLUSH_BACKEND_PANEL 0
#define LVGL_FLUSH_BACKEND_GFX   1
#ifndef ST7305_LVGL_PORT_FLUSH_BACKEND
#define ST7305_LVGL_PORT_FLUSH_BACKEND LVGL_FLUSH_BACKEND_PANEL
#endif

#ifndef ST7305_LVGL_PORT_COLOR_FORMAT
#define ST7305_LVGL_PORT_COLOR_FORMAT LV_COLOR_FORMAT_RGB565
#endif

static bsp_lcd_handle_t s_lcd = {0};
static st7305_gfx_t s_gfx = {0};
static bool s_gfx_ready = false;
static uint8_t *s_lvgl_mono_fb = NULL;
static size_t s_lvgl_mono_fb_bytes = 0;

static inline void mono_fb_put_pixel(int x, int y, bool is_black)
{
    int bit_idx = y * s_lcd.width + x;
    int byte_idx = bit_idx >> 3;
    uint8_t mask = (uint8_t)(1U << (7 - (bit_idx & 0x7)));
    if (is_black) {
        s_lvgl_mono_fb[byte_idx] |= mask;
    } else {
        s_lvgl_mono_fb[byte_idx] &= (uint8_t)~mask;
    }
}

static void lvgl_flush_area_to_mono_fb(lv_display_t *disp, const lv_area_t *area, const uint8_t *px_map)
{
    int x1 = area->x1 < 0 ? 0 : area->x1;
    int y1 = area->y1 < 0 ? 0 : area->y1;
    int x2 = area->x2 >= s_lcd.width ? (s_lcd.width - 1) : area->x2;
    int y2 = area->y2 >= s_lcd.height ? (s_lcd.height - 1) : area->y2;
    int area_w = area->x2 - area->x1 + 1;
    int area_h = area->y2 - area->y1 + 1;

    lv_color_format_t cf = lv_display_get_color_format(disp);
    if (cf == LV_COLOR_FORMAT_I1) {
        const uint8_t *src = px_map + 8; /* Skip LVGL I1 palette bytes */
        size_t src_stride = lv_draw_buf_width_to_stride((uint32_t)area_w, LV_COLOR_FORMAT_I1);
        for (int y = 0; y < area_h; y++) {
            const uint8_t *row = src + (size_t)y * src_stride;
            int dy = y + area->y1;
            if (dy < y1 || dy > y2) {
                continue;
            }
            for (int x = 0; x < area_w; x++) {
                int dx = x + area->x1;
                if (dx < x1 || dx > x2) {
                    continue;
                }
                bool black = (row[x >> 3] & (1U << (7 - (x & 0x7)))) != 0;
                mono_fb_put_pixel(dx, dy, black);
            }
        }
        return;
    }

    if (cf == LV_COLOR_FORMAT_RGB565) {
        size_t src_stride = lv_draw_buf_width_to_stride((uint32_t)area_w, LV_COLOR_FORMAT_RGB565);
        for (int y = 0; y < area_h; y++) {
            const uint16_t *row = (const uint16_t *)(px_map + (size_t)y * src_stride);
            int dy = y + area->y1;
            if (dy < y1 || dy > y2) {
                continue;
            }
            for (int x = 0; x < area_w; x++) {
                int dx = x + area->x1;
                if (dx < x1 || dx > x2) {
                    continue;
                }
                bool black = (row[x] < 0x7fff);
                mono_fb_put_pixel(dx, dy, black);
            }
        }
    }
}

static void st7305_lvgl_port_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    if (!s_lvgl_mono_fb) {
        lvgl_port_flush_ready(disp);
        return;
    }

    lvgl_flush_area_to_mono_fb(disp, area, px_map);
#if (ST7305_LVGL_PORT_FLUSH_BACKEND == LVGL_FLUSH_BACKEND_GFX)
    if (s_gfx_ready && s_gfx.framebuffer) {
        memcpy(s_gfx.framebuffer, s_lvgl_mono_fb, s_lvgl_mono_fb_bytes);
        st7305_gfx_refresh(&s_gfx);
    }
#else
    esp_lcd_panel_draw_bitmap(s_lcd.panel_handle, 0, 0, s_lcd.width, s_lcd.height, s_lvgl_mono_fb);
    esp_lcd_st7305_refresh(s_lcd.panel_handle);
#endif
    lvgl_port_flush_ready(disp);
}

esp_err_t test_st7305_lvgl_port_run(void)
{
    esp_err_t ret = bsp_lcd_init(&s_lcd);
    ESP_RETURN_ON_ERROR(ret, TAG, "bsp_lcd_init failed");

    ret = esp_lcd_panel_reset(s_lcd.panel_handle);
    ESP_RETURN_ON_ERROR(ret, TAG, "panel reset failed");

    ret = esp_lcd_panel_init(s_lcd.panel_handle);
    ESP_RETURN_ON_ERROR(ret, TAG, "panel init failed");

    ret = esp_lcd_panel_invert_color(s_lcd.panel_handle, false);
    ESP_RETURN_ON_ERROR(ret, TAG, "invert config failed");

    ret = esp_lcd_panel_disp_on_off(s_lcd.panel_handle, true);
    ESP_RETURN_ON_ERROR(ret, TAG, "display on failed");

    s_lvgl_mono_fb_bytes = ((size_t)s_lcd.width * (size_t)s_lcd.height) / 8;
    s_lvgl_mono_fb = heap_caps_calloc(1, s_lvgl_mono_fb_bytes, MALLOC_CAP_8BIT);
    ESP_RETURN_ON_FALSE(s_lvgl_mono_fb, ESP_ERR_NO_MEM, TAG, "alloc mono fb failed");

#if (ST7305_LVGL_PORT_FLUSH_BACKEND == LVGL_FLUSH_BACKEND_GFX)
    st7305_gfx_io_config_t io_cfg = {
        .spi_host = BSP_LCD_SPI_HOST,
        .sclk_io_num = BSP_LCD_SCK,
        .mosi_io_num = BSP_LCD_MOSI,
        .cs_io_num = BSP_LCD_CS,
        .dc_io_num = BSP_LCD_DC,
        .rst_io_num = BSP_LCD_RST,
        .pclk_hz = BSP_LCD_PIXEL_CLOCK_HZ,
        .spi_mode = BSP_LCD_SPI_MODE,
        .width = s_lcd.width,
        .height = s_lcd.height,
    };
    ret = st7305_gfx_create(&io_cfg, &s_gfx);
    ESP_RETURN_ON_ERROR(ret, TAG, "st7305_gfx_create failed");
    s_gfx_ready = true;
    ESP_LOGI(TAG, "LVGL port flush backend: GFX");
#else
    ESP_LOGI(TAG, "LVGL port flush backend: PANEL");
#endif

    const lvgl_port_cfg_t port_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    ret = lvgl_port_init(&port_cfg);
    ESP_RETURN_ON_ERROR(ret, TAG, "lvgl_port_init failed");

    /* Prevent LVGL task from flushing with esp_lvgl_port default callback
     * before we install ST7305-specific flush logic. */
    ret = lvgl_port_stop();
    ESP_RETURN_ON_ERROR(ret, TAG, "lvgl_port_stop failed");

    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle = s_lcd.io_handle,
        .panel_handle = s_lcd.panel_handle,
        .control_handle = NULL,
        .buffer_size = (uint32_t)s_lcd.width * (uint32_t)s_lcd.height,
        .double_buffer = false,
        .trans_size = 0,
        .hres = s_lcd.width,
        .vres = s_lcd.height,
        .monochrome = true,
        .rotation = {
            .swap_xy = false,
            .mirror_x = false,
            .mirror_y = false,
        },
        .rounder_cb = NULL,
        .color_format = ST7305_LVGL_PORT_COLOR_FORMAT,
        .flags = {
            .buff_dma = false,
            .buff_spiram = false,
            .sw_rotate = false,
            .swap_bytes = false,
            .full_refresh = true,
            .direct_mode = false,
        },
    };

    lv_display_t *disp = lvgl_port_add_disp(&disp_cfg);
    ESP_RETURN_ON_FALSE(disp, ESP_FAIL, TAG, "lvgl_port_add_disp failed");

    lv_display_set_flush_cb(disp, st7305_lvgl_port_flush_cb);

    ret = lvgl_port_resume();
    ESP_RETURN_ON_ERROR(ret, TAG, "lvgl_port_resume failed");

    ESP_RETURN_ON_FALSE(lvgl_port_lock(0), ESP_FAIL, TAG, "lvgl_port_lock failed");

    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);

    lv_obj_t *label = lv_label_create(scr);
    lv_label_set_text(label, "LVGL v9 + esp_lvgl_port");
    lv_obj_set_style_text_color(label, lv_color_black(), 0);
    lv_obj_center(label);

    lvgl_port_unlock();

    vTaskDelay(pdMS_TO_TICKS(5000));

    if (s_gfx_ready) {
        st7305_gfx_destroy(&s_gfx);
        s_gfx_ready = false;
    }

    if (s_lvgl_mono_fb) {
        free(s_lvgl_mono_fb);
        s_lvgl_mono_fb = NULL;
        s_lvgl_mono_fb_bytes = 0;
    }

    ESP_LOGI(TAG, "LVGL port test completed");
    return ESP_OK;
}
