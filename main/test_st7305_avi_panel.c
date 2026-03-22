/**
 * @file test_st7305_avi_panel.c
 * @brief AVI video player test for ST7305 using esp_lcd_panel
 */

#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/sdmmc_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "rom/tjpgd.h"
#include "avi_player.h"
#include "esp_lcd_st7305.h"
#include "test_st7305_avi_panel.h"

static const char *TAG = "ST7305_AVI_P";

/* SD card pins (Waveshare ESP32-S3-RLCD-4.2 TF slot) */
#define AVI_SD_CLK       GPIO_NUM_38
#define AVI_SD_CMD       GPIO_NUM_21
#define AVI_SD_D0        GPIO_NUM_39

/* LCD pins */
#define AVI_LCD_SPI_HOST SPI2_HOST
#define AVI_LCD_SCK      GPIO_NUM_11
#define AVI_LCD_MOSI     GPIO_NUM_12
#define AVI_LCD_CS       GPIO_NUM_40
#define AVI_LCD_DC       GPIO_NUM_5
#define AVI_LCD_RST      GPIO_NUM_41
#define AVI_LCD_PCLK_HZ  (20 * 1000 * 1000)
#define AVI_LCD_WIDTH    LCD_ST7305_WIDTH
#define AVI_LCD_HEIGHT   LCD_ST7305_HEIGHT

#define AVI_TEST_FRAME_WIDTH   128
#define AVI_TEST_FRAME_HEIGHT  128
#define AVI_GRAY_FRAME_BYTES   (AVI_TEST_FRAME_WIDTH * AVI_TEST_FRAME_HEIGHT)
#define AVI_PANEL_FB_BYTES     ((AVI_LCD_WIDTH * AVI_LCD_HEIGHT) / 8)

/* Render mode: 1 = centered 128x128 window, 0 = scale to full panel. */
#define AVI_RENDER_WINDOWED      1

/* Border mode for the centered window: 1 = draw white border, 0 = no border. */
#define AVI_WINDOW_BORDER_ENABLE 1

#define AVI_JPEG_WORKBUF_BYTES   (32 * 1024)
#define AVI_EVT_DONE             (1u << 0)

typedef struct {
    esp_lcd_panel_handle_t panel;
    const uint8_t *jpeg_data;
    size_t jpeg_size;
    size_t jpeg_pos;
    uint8_t *gray_frame;
    size_t gray_capacity;
    uint8_t *panel_fb;
    size_t panel_fb_size;
    uint32_t frame_w;
    uint32_t frame_h;
    EventGroupHandle_t events;
} avi_panel_ctx_t;

static UINT tjpgd_input_cb(JDEC *jd, BYTE *buf, UINT len);
static UINT tjpgd_output_cb(JDEC *jd, void *bitmap, JRECT *rect);

static inline void avi_fb_set_pixel(uint8_t *fb, uint16_t width, uint16_t x, uint16_t y, uint8_t color)
{
    size_t pixel_index = (size_t)y * width + x;
    size_t byte_index = pixel_index >> 3;
    uint8_t bit_index = 7 - (pixel_index & 0x07);

    if (color) {
        fb[byte_index] |= (uint8_t)(1u << bit_index);
    } else {
        fb[byte_index] &= (uint8_t)~(1u << bit_index);
    }
}

static void avi_fb_draw_rect(uint8_t *fb, uint16_t width, uint16_t height,
                             uint16_t x, uint16_t y, uint16_t rect_w, uint16_t rect_h, uint8_t color)
{
    if (rect_w == 0 || rect_h == 0 || x >= width || y >= height) {
        return;
    }

    uint16_t x_end = x + rect_w;
    uint16_t y_end = y + rect_h;
    if (x_end > width) {
        x_end = width;
    }
    if (y_end > height) {
        y_end = height;
    }

    for (uint16_t dx = x; dx < x_end; dx++) {
        avi_fb_set_pixel(fb, width, dx, y, color);
        avi_fb_set_pixel(fb, width, dx, (uint16_t)(y_end - 1), color);
    }
    for (uint16_t dy = y; dy < y_end; dy++) {
        avi_fb_set_pixel(fb, width, x, dy, color);
        avi_fb_set_pixel(fb, width, (uint16_t)(x_end - 1), dy, color);
    }
}

static void avi_draw_video_frame(uint8_t *panel_fb, const uint8_t *gray_frame,
                                 uint32_t frame_w, uint32_t frame_h)
{
    memset(panel_fb, 0x00, AVI_PANEL_FB_BYTES);

#if AVI_RENDER_WINDOWED
    uint16_t window_x = (AVI_LCD_WIDTH - AVI_TEST_FRAME_WIDTH) / 2;
    uint16_t window_y = (AVI_LCD_HEIGHT - AVI_TEST_FRAME_HEIGHT) / 2;

    for (uint16_t dy = 0; dy < AVI_TEST_FRAME_HEIGHT; dy++) {
        for (uint16_t dx = 0; dx < AVI_TEST_FRAME_WIDTH; dx++) {
            uint8_t gray = gray_frame[(size_t)dy * frame_w + dx];
            avi_fb_set_pixel(panel_fb, AVI_LCD_WIDTH, (uint16_t)(window_x + dx), (uint16_t)(window_y + dy),
                             gray >= 128u ? 0u : 1u);
        }
    }

#if AVI_WINDOW_BORDER_ENABLE
    if (window_x > 0 && window_y > 0 &&
        (window_x + AVI_TEST_FRAME_WIDTH) < AVI_LCD_WIDTH &&
        (window_y + AVI_TEST_FRAME_HEIGHT) < AVI_LCD_HEIGHT) {
        avi_fb_draw_rect(panel_fb, AVI_LCD_WIDTH, AVI_LCD_HEIGHT,
                         (uint16_t)(window_x - 1), (uint16_t)(window_y - 1),
                         AVI_TEST_FRAME_WIDTH + 2, AVI_TEST_FRAME_HEIGHT + 2, 0u);
    }
#endif
#else
    for (uint16_t dy = 0; dy < AVI_LCD_HEIGHT; dy++) {
        uint32_t sy = (uint32_t)dy * frame_h / AVI_LCD_HEIGHT;
        if (sy >= frame_h) {
            sy = frame_h - 1;
        }
        for (uint16_t dx = 0; dx < AVI_LCD_WIDTH; dx++) {
            uint32_t sx = (uint32_t)dx * frame_w / AVI_LCD_WIDTH;
            if (sx >= frame_w) {
                sx = frame_w - 1;
            }
            uint8_t gray = gray_frame[sy * frame_w + sx];
            avi_fb_set_pixel(panel_fb, AVI_LCD_WIDTH, dx, dy, gray >= 128u ? 0u : 1u);
        }
    }
#endif
}

static esp_lcd_panel_handle_t avi_panel_create(void)
{
    spi_bus_config_t buscfg = ST7305_PANEL_BUS_SPI_CONFIG(AVI_LCD_SCK, AVI_LCD_MOSI, AVI_LCD_WIDTH * AVI_LCD_HEIGHT * 2);
    esp_err_t ret = spi_bus_initialize(AVI_LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (ret == ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "SPI bus already initialized, reusing existing bus");
    } else {
        ESP_ERROR_CHECK(ret);
    }

    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = ST7305_PANEL_IO_SPI_CONFIG(AVI_LCD_CS, AVI_LCD_DC, AVI_LCD_PCLK_HZ, NULL, NULL);
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)AVI_LCD_SPI_HOST, &io_config, &io_handle));

    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = AVI_LCD_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .flags = {
            .reset_active_high = 0,
        },
        .vendor_config = NULL,
    };

    esp_lcd_panel_handle_t panel = NULL;
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7305(io_handle, &panel_config, &panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel, false, false));
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(panel, false));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel, false));
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel, true));
    return panel;
}

static void video_frame_cb(frame_data_t *data, void *arg)
{
    avi_panel_ctx_t *ctx = (avi_panel_ctx_t *)arg;

    if (!ctx || !data || data->type != FRAME_TYPE_VIDEO) {
        return;
    }

    JDEC dec;
    JRESULT jr;
    void *workbuf = NULL;

    ctx->jpeg_data = data->data;
    ctx->jpeg_size = data->data_bytes;
    ctx->jpeg_pos = 0;

    workbuf = heap_caps_malloc(AVI_JPEG_WORKBUF_BYTES, MALLOC_CAP_8BIT);
    if (!workbuf) {
        ESP_LOGW(TAG, "no mem for JPEG workbuf");
        return;
    }

    jr = jd_prepare(&dec, tjpgd_input_cb, workbuf, AVI_JPEG_WORKBUF_BYTES, ctx);
    if (jr != JDR_OK) {
        ESP_LOGW(TAG, "jd_prepare failed: %d", jr);
        free(workbuf);
        return;
    }

    size_t need = (size_t)dec.width * (size_t)dec.height;
    if (need == 0) {
        free(workbuf);
        return;
    }
    if (dec.width != AVI_TEST_FRAME_WIDTH || dec.height != AVI_TEST_FRAME_HEIGHT) {
        ESP_LOGW(TAG, "unexpected frame size %ux%u, expected %ux%u",
                 (unsigned)dec.width, (unsigned)dec.height,
                 AVI_TEST_FRAME_WIDTH, AVI_TEST_FRAME_HEIGHT);
        free(workbuf);
        return;
    }
    if (ctx->gray_capacity < need || ctx->gray_frame == NULL || ctx->panel_fb == NULL) {
        ESP_LOGW(TAG, "frame buffers not initialized for %u bytes", (unsigned)need);
        free(workbuf);
        return;
    }

    memset(ctx->gray_frame, 0, need);
    ctx->frame_w = dec.width;
    ctx->frame_h = dec.height;

    jr = jd_decomp(&dec, tjpgd_output_cb, 0);
    free(workbuf);
    if (jr != JDR_OK) {
        ESP_LOGW(TAG, "jd_decomp failed: %d", jr);
        return;
    }

    // Yield to allow watchdog to monitor other tasks
    vTaskDelay(1);

    avi_draw_video_frame(ctx->panel_fb, ctx->gray_frame, ctx->frame_w, ctx->frame_h);
    esp_lcd_panel_draw_bitmap(ctx->panel, 0, 0, AVI_LCD_WIDTH, AVI_LCD_HEIGHT, ctx->panel_fb);
    esp_lcd_st7305_refresh(ctx->panel);
}

static UINT tjpgd_input_cb(JDEC *jd, BYTE *buf, UINT len)
{
    avi_panel_ctx_t *ctx = (avi_panel_ctx_t *)jd->device;
    if (!ctx) {
        return 0;
    }

    size_t remain = (ctx->jpeg_pos < ctx->jpeg_size) ? (ctx->jpeg_size - ctx->jpeg_pos) : 0;
    if (len > remain) {
        len = (UINT)remain;
    }

    if (buf) {
        memcpy(buf, ctx->jpeg_data + ctx->jpeg_pos, len);
    }
    ctx->jpeg_pos += len;
    return len;
}

static UINT tjpgd_output_cb(JDEC *jd, void *bitmap, JRECT *rect)
{
    avi_panel_ctx_t *ctx = (avi_panel_ctx_t *)jd->device;
    const uint8_t *rgb = (const uint8_t *)bitmap;

    if (!ctx || !ctx->gray_frame || !rect || !rgb) {
        return 0;
    }

    uint32_t block_w = (uint32_t)rect->right - (uint32_t)rect->left + 1;
    uint32_t block_h = (uint32_t)rect->bottom - (uint32_t)rect->top + 1;

    static uint32_t row_count = 0;
    for (uint32_t by = 0; by < block_h; by++) {
        uint32_t y = (uint32_t)rect->top + by;
        if (y >= ctx->frame_h) {
            continue;
        }
        for (uint32_t bx = 0; bx < block_w; bx++) {
            uint32_t x = (uint32_t)rect->left + bx;
            if (x >= ctx->frame_w) {
                continue;
            }

            uint32_t p = (by * block_w + bx) * 3;
            uint8_t r = rgb[p + 0];
            uint8_t g = rgb[p + 1];
            uint8_t b = rgb[p + 2];
            uint8_t gray = (uint8_t)(((uint16_t)r * 30 + (uint16_t)g * 59 + (uint16_t)b * 11) / 100);
            ctx->gray_frame[y * ctx->frame_w + x] = gray;
        }
        // Yield every 4 rows to prevent watchdog timeout
        if ((++row_count & 0x3) == 0) {
            vTaskDelay(0);
        }
    }

    return 1;
}

static void audio_frame_cb(frame_data_t *data, void *arg)
{
    (void)data;
    (void)arg;
}

static void avi_end_cb(void *arg)
{
    avi_panel_ctx_t *ctx = (avi_panel_ctx_t *)arg;
    if (ctx && ctx->events) {
        xEventGroupSetBits(ctx->events, AVI_EVT_DONE);
    }
}

esp_err_t test_st7305_avi_panel_run(const char *avi_path)
{
    esp_err_t ret = ESP_OK;
    sdmmc_card_t *sd_card = NULL;
    uint8_t *avi_data = NULL;
    size_t avi_size = 0;
    avi_panel_ctx_t ctx = {0};
    avi_player_handle_t player = NULL;
    const char *mount_point = "/sdcard";

    esp_vfs_fat_sdmmc_mount_config_t mnt_cfg = {
        .format_if_mount_failed = false,
        .max_files = 4,
        .allocation_unit_size = 16 * 1024,
    };

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.flags = SDMMC_HOST_FLAG_1BIT | SDMMC_HOST_FLAG_DEINIT_ARG;
    host.max_freq_khz = SDMMC_FREQ_PROBING;
    host.command_timeout_ms = 2000;

    sdmmc_slot_config_t slot_cfg = SDMMC_SLOT_CONFIG_DEFAULT();
    slot_cfg.clk = AVI_SD_CLK;
    slot_cfg.cmd = AVI_SD_CMD;
    slot_cfg.d0 = AVI_SD_D0;
    slot_cfg.d1 = GPIO_NUM_NC;
    slot_cfg.d2 = GPIO_NUM_NC;
    slot_cfg.d3 = GPIO_NUM_NC;
    slot_cfg.cd = GPIO_NUM_NC;
    slot_cfg.wp = GPIO_NUM_NC;
    slot_cfg.width = 1;
    slot_cfg.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    gpio_set_pull_mode(AVI_SD_CMD, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(AVI_SD_D0, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(AVI_SD_CLK, GPIO_FLOATING);
    vTaskDelay(pdMS_TO_TICKS(10));

    ESP_LOGI(TAG, "Mounting SD card (1-bit SDMMC, %d kHz) ...", host.max_freq_khz);
    ESP_RETURN_ON_ERROR(
        esp_vfs_fat_sdmmc_mount(mount_point, &host, &slot_cfg, &mnt_cfg, &sd_card),
        TAG, "SD mount failed");

    FILE *fp = fopen(avi_path, "rb");
    if (!fp) {
        ESP_LOGE(TAG, "Cannot open '%s'", avi_path);
        esp_vfs_fat_sdcard_unmount(mount_point, sd_card);
        return ESP_ERR_NOT_FOUND;
    }

    fseek(fp, 0, SEEK_END);
    avi_size = (size_t)ftell(fp);
    rewind(fp);

    ESP_LOGI(TAG, "AVI size: %u bytes", (unsigned)avi_size);

    avi_data = heap_caps_malloc(avi_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!avi_data) {
        ESP_LOGE(TAG, "PSRAM alloc failed for %u bytes", (unsigned)avi_size);
        fclose(fp);
        esp_vfs_fat_sdcard_unmount(mount_point, sd_card);
        return ESP_ERR_NO_MEM;
    }

    if (fread(avi_data, 1, avi_size, fp) != avi_size) {
        ESP_LOGE(TAG, "File read error");
        fclose(fp);
        ret = ESP_FAIL;
        goto err_free_avi;
    }
    fclose(fp);

    esp_vfs_fat_sdcard_unmount(mount_point, sd_card);
    sd_card = NULL;

    ctx.panel = avi_panel_create();
    ctx.gray_frame = heap_caps_malloc(AVI_GRAY_FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    ctx.panel_fb = heap_caps_malloc(AVI_PANEL_FB_BYTES, MALLOC_CAP_8BIT);
    if (!ctx.gray_frame || !ctx.panel_fb) {
        ret = ESP_ERR_NO_MEM;
        ESP_LOGE(TAG, "frame buffer alloc failed");
        goto err_destroy_panel;
    }
    ctx.gray_capacity = AVI_GRAY_FRAME_BYTES;
    ctx.panel_fb_size = AVI_PANEL_FB_BYTES;
    memset(ctx.panel_fb, 0x00, ctx.panel_fb_size);

    ctx.events = xEventGroupCreate();
    if (!ctx.events) {
        ret = ESP_ERR_NO_MEM;
        goto err_destroy_panel;
    }

    avi_player_config_t player_cfg = {
        .buffer_size = 64 * 1024,
        .video_cb = video_frame_cb,
        .audio_cb = audio_frame_cb,
        .audio_set_clock_cb = NULL,
        .avi_play_end_cb = avi_end_cb,
        .priority = 5,
        .coreID = tskNO_AFFINITY,
        .user_data = &ctx,
        .stack_size = 8 * 1024,
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 1, 0)
        .stack_in_psram = true,
#endif
    };

    ret = avi_player_init(player_cfg, &player);
    ESP_GOTO_ON_ERROR(ret, err_delete_events, TAG, "avi_player_init failed");

    memset(ctx.panel_fb, 0x00, ctx.panel_fb_size);
    esp_lcd_panel_draw_bitmap(ctx.panel, 0, 0, AVI_LCD_WIDTH, AVI_LCD_HEIGHT, ctx.panel_fb);
    esp_lcd_st7305_refresh(ctx.panel);

    ESP_LOGI(TAG, "Starting AVI playback (panel API): %s", avi_path);
    ret = avi_player_play_from_memory(player, avi_data, avi_size);
    ESP_GOTO_ON_ERROR(ret, err_deinit_player, TAG, "playback start failed");

    xEventGroupWaitBits(ctx.events, AVI_EVT_DONE, pdTRUE, pdFALSE, pdMS_TO_TICKS(10 * 60 * 1000));
    ESP_LOGI(TAG, "Playback finished");

err_deinit_player:
    avi_player_deinit(player);
err_delete_events:
    if (ctx.events) {
        vEventGroupDelete(ctx.events);
    }
err_destroy_panel:
    free(ctx.gray_frame);
    free(ctx.panel_fb);
    if (ctx.panel) {
        esp_lcd_panel_disp_on_off(ctx.panel, false);
        esp_lcd_panel_del(ctx.panel);
    }
err_free_avi:
    free(avi_data);
    return ret;
}