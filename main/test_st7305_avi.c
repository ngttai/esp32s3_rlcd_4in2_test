/**
 * @file test_st7305_avi.c
 * @brief AVI video player test for ST7305 monochrome reflective display
 *
 * Flow:
 *  1. Mount SD card via SDMMC (GPIO38/21/39).
 *  2. Load entire AVI file into PSRAM.
 *  3. Unmount SD card.
 *  4. Initialise LCD via SPI2.
 *  5. Decode each MJPEG frame with TinyJPEG decoder from ROM.
 *  6. Init AVI player, play from PSRAM memory buffer.
 *  7. In the video callback:
 *       a. Decode MJPEG frame to RGB888 blocks (TinyJPEG ROM).
 *       b. Convert RGB to grayscale.
 *       c. Render either full-screen scaled output or a centered 128x128 window.
 *       d. Threshold: gray >= 128 → white (0), else black (1).
 *       e. Optionally draw a white border around the video window.
 *       f. Write 1-bpp framebuffer, call st7305_gfx_refresh().
 *  8. Wait for play-end event, then clean up.
 */

#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "driver/gpio.h"
#include "driver/sdmmc_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "rom/tjpgd.h"
#include "avi_player.h"
#include "esp_lcd_st7305_gfx.h"

static const char *TAG = "ST7305_AVI";

/* ─── SD card pins (Waveshare ESP32-S3-RLCD-4.2 TF slot) ───────────────── */
#define AVI_SD_CLK       GPIO_NUM_38   /* BSP_SD_CLK                         */
#define AVI_SD_CMD       GPIO_NUM_21   /* BSP_SD_CMD                         */
#define AVI_SD_D0        GPIO_NUM_39   /* BSP_SD_D0                          */

/* ─── LCD pins ───────────────────────────────────────────────────────────── */
#define AVI_LCD_SPI_HOST SPI2_HOST
#define AVI_LCD_SCK      GPIO_NUM_11
#define AVI_LCD_MOSI     GPIO_NUM_12
#define AVI_LCD_CS       GPIO_NUM_40
#define AVI_LCD_DC       GPIO_NUM_5
#define AVI_LCD_RST      GPIO_NUM_41
#define AVI_LCD_PCLK_HZ  (20 * 1000 * 1000)
#define AVI_LCD_WIDTH    400
#define AVI_LCD_HEIGHT   300

#define AVI_TEST_FRAME_WIDTH   128
#define AVI_TEST_FRAME_HEIGHT  128
#define AVI_GRAY_FRAME_BYTES   (AVI_TEST_FRAME_WIDTH * AVI_TEST_FRAME_HEIGHT)

/* Render mode: 1 = centered 128x128 window, 0 = scale to full panel. */
#define AVI_RENDER_WINDOWED      1

/* Border mode for the centered window: 1 = draw white border, 0 = no border. */
#define AVI_WINDOW_BORDER_ENABLE 1

/* TinyJPEG work buffer for entropy decode and IDCT. */
#define AVI_JPEG_WORKBUF_BYTES   (32 * 1024)

/* ─── Event bit used to signal end-of-playback ───────────────────────────── */
#define AVI_EVT_DONE     (1u << 0)

/* ─── Context passed to AVI player callbacks ─────────────────────────────── */
typedef struct {
    st7305_gfx_t         gfx;
    const uint8_t       *jpeg_data;
    size_t               jpeg_size;
    size_t               jpeg_pos;
    uint8_t             *gray_frame;     /* Full grayscale frame (w*h bytes)  */
    size_t               gray_capacity;
    uint32_t             frame_w;
    uint32_t             frame_h;
    EventGroupHandle_t   events;
} avi_ctx_t;

static UINT tjpgd_input_cb(JDEC *jd, BYTE *buf, UINT len);
static UINT tjpgd_output_cb(JDEC *jd, void *bitmap, JRECT *rect);

static void avi_draw_video_frame(st7305_gfx_t *gfx, const uint8_t *gray_frame,
                                 uint32_t frame_w, uint32_t frame_h)
{
#if AVI_RENDER_WINDOWED
    uint16_t window_x = (gfx->width - AVI_TEST_FRAME_WIDTH) / 2;
    uint16_t window_y = (gfx->height - AVI_TEST_FRAME_HEIGHT) / 2;

    for (uint16_t dy = 0; dy < AVI_TEST_FRAME_HEIGHT; dy++) {
        for (uint16_t dx = 0; dx < AVI_TEST_FRAME_WIDTH; dx++) {
            uint8_t gray = gray_frame[(size_t)dy * frame_w + dx];
            st7305_gfx_draw_pixel(gfx, window_x + dx, window_y + dy,
                                  gray >= 128u ? 0u : 1u);
        }
    }

#if AVI_WINDOW_BORDER_ENABLE
    if (window_x > 0 && window_y > 0 &&
        (window_x + AVI_TEST_FRAME_WIDTH) < gfx->width &&
        (window_y + AVI_TEST_FRAME_HEIGHT) < gfx->height) {
        st7305_gfx_draw_rect(gfx, window_x - 1, window_y - 1,
                             AVI_TEST_FRAME_WIDTH + 2, AVI_TEST_FRAME_HEIGHT + 2, 0);
    }
#endif
#else
    uint16_t disp_w = gfx->width;
    uint16_t disp_h = gfx->height;

    for (uint16_t dy = 0; dy < disp_h; dy++) {
        uint32_t sy = (uint32_t)dy * frame_h / disp_h;
        if (sy >= frame_h) {
            sy = frame_h - 1;
        }
        for (uint16_t dx = 0; dx < disp_w; dx++) {
            uint32_t sx = (uint32_t)dx * frame_w / disp_w;
            if (sx >= frame_w) {
                sx = frame_w - 1;
            }
            uint8_t gray = gray_frame[sy * frame_w + sx];
            st7305_gfx_draw_pixel(gfx, dx, dy, gray >= 128u ? 0u : 1u);
        }
    }
#endif
}

/* ─────────────────────────────────────────────────────────────────────────── *
 *  Video frame callback                                                       *
 * ─────────────────────────────────────────────────────────────────────────── */
static void video_frame_cb(frame_data_t *data, void *arg)
{
    avi_ctx_t *ctx = (avi_ctx_t *)arg;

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
    if (ctx->gray_capacity < need || ctx->gray_frame == NULL) {
        ESP_LOGW(TAG, "gray frame buffer not initialized for %u bytes", (unsigned)need);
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

    avi_draw_video_frame(&ctx->gfx, ctx->gray_frame, ctx->frame_w, ctx->frame_h);
    st7305_gfx_refresh(&ctx->gfx);
}

static UINT tjpgd_input_cb(JDEC *jd, BYTE *buf, UINT len)
{
    avi_ctx_t *ctx = (avi_ctx_t *)jd->device;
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
    avi_ctx_t *ctx = (avi_ctx_t *)jd->device;
    const uint8_t *rgb = (const uint8_t *)bitmap;

    if (!ctx || !ctx->gray_frame || !rect || !rgb) {
        return 0;
    }

    uint32_t block_w = (uint32_t)rect->right - (uint32_t)rect->left + 1;
    uint32_t block_h = (uint32_t)rect->bottom - (uint32_t)rect->top + 1;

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

            uint32_t p = (by * block_w + bx) * 3; // JD_FORMAT=0 => RGB888
            uint8_t r = rgb[p + 0];
            uint8_t g = rgb[p + 1];
            uint8_t b = rgb[p + 2];
            uint8_t gray = (uint8_t)(((uint16_t)r * 30 + (uint16_t)g * 59 + (uint16_t)b * 11) / 100);
            ctx->gray_frame[y * ctx->frame_w + x] = gray;
        }
    }

    return 1;
}

/* ─────────────────────────────────────────────────────────────────────────── */
static void audio_frame_cb(frame_data_t *data, void *arg)
{
    /* Audio not used on this display-only demo */
    (void)data;
    (void)arg;
}

/* ─────────────────────────────────────────────────────────────────────────── */
static void avi_end_cb(void *arg)
{
    avi_ctx_t *ctx = (avi_ctx_t *)arg;
    if (ctx && ctx->events) {
        xEventGroupSetBits(ctx->events, AVI_EVT_DONE);
    }
}

/* ─────────────────────────────────────────────────────────────────────────── *
 *  Public entry point                                                          *
 * ─────────────────────────────────────────────────────────────────────────── */
esp_err_t test_st7305_avi_run(const char *avi_path)
{
    esp_err_t ret = ESP_OK;

    sdmmc_card_t   *sd_card  = NULL;
    uint8_t        *avi_data = NULL;
    size_t          avi_size = 0;
    avi_ctx_t       ctx      = {0};
    avi_player_handle_t player = NULL;
    const char *mount_point = "/sdcard";

    /* ════════════════════════════════════════════════════════════════════════
     * 1. Mount SD card over 1-bit SDMMC using the board TF-card pins.
     * ════════════════════════════════════════════════════════════════════════ */
    esp_vfs_fat_sdmmc_mount_config_t mnt_cfg = {
        .format_if_mount_failed = false,
        .max_files              = 4,
        .allocation_unit_size   = 16 * 1024,
    };

    sdmmc_host_t host = SDMMC_HOST_DEFAULT();   /* slot 1, GPIO-matrix */
    host.flags = SDMMC_HOST_FLAG_1BIT | SDMMC_HOST_FLAG_DEINIT_ARG;
    host.max_freq_khz = SDMMC_FREQ_PROBING;
    host.command_timeout_ms = 2000;

    sdmmc_slot_config_t slot_cfg = SDMMC_SLOT_CONFIG_DEFAULT();
    slot_cfg.clk   = AVI_SD_CLK;
    slot_cfg.cmd   = AVI_SD_CMD;
    slot_cfg.d0    = AVI_SD_D0;
    slot_cfg.d1    = GPIO_NUM_NC;
    slot_cfg.d2    = GPIO_NUM_NC;
    slot_cfg.d3    = GPIO_NUM_NC;
    slot_cfg.cd    = GPIO_NUM_NC;
    slot_cfg.wp    = GPIO_NUM_NC;
    slot_cfg.width = 1;
    slot_cfg.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

    // This board only exposes CMD/CLK/D0. Enable pull-ups explicitly on the two
    // lines that require them and give the card a short settle time.
    gpio_set_pull_mode(AVI_SD_CMD, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(AVI_SD_D0, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(AVI_SD_CLK, GPIO_FLOATING);
    vTaskDelay(pdMS_TO_TICKS(10));

    ESP_LOGI(TAG, "Mounting SD card (1-bit SDMMC, %d kHz) ...", host.max_freq_khz);
    ESP_RETURN_ON_ERROR(
        esp_vfs_fat_sdmmc_mount(mount_point, &host, &slot_cfg, &mnt_cfg, &sd_card),
        TAG, "SD mount failed");

    sdmmc_card_print_info(stdout, sd_card);

    /* ════════════════════════════════════════════════════════════════════════
     * 2. Read AVI file into PSRAM
     * ════════════════════════════════════════════════════════════════════════ */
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
    ESP_LOGI(TAG, "AVI loaded into PSRAM");

    /* ════════════════════════════════════════════════════════════════════════
     * 3. Unmount SD once the AVI has been copied into PSRAM.
     * ════════════════════════════════════════════════════════════════════════ */
    esp_vfs_fat_sdcard_unmount(mount_point, sd_card);
    sd_card = NULL;
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_LOGI(TAG, "SD unmounted after buffering AVI into PSRAM");

    /* ════════════════════════════════════════════════════════════════════════
     * 4. Initialise LCD.
     * ════════════════════════════════════════════════════════════════════════ */
    st7305_gfx_io_config_t lcd_cfg = {
        .spi_host    = AVI_LCD_SPI_HOST,
        .sclk_io_num = AVI_LCD_SCK,
        .mosi_io_num = AVI_LCD_MOSI,
        .cs_io_num   = AVI_LCD_CS,
        .dc_io_num   = AVI_LCD_DC,
        .rst_io_num  = AVI_LCD_RST,
        .pclk_hz     = AVI_LCD_PCLK_HZ,
        .spi_mode    = 0,
        .width       = AVI_LCD_WIDTH,
        .height      = AVI_LCD_HEIGHT,
    };

    ret = st7305_gfx_create(&lcd_cfg, &ctx.gfx);
    ESP_GOTO_ON_ERROR(ret, err_free_avi, TAG, "LCD init failed");

    ctx.gray_frame = heap_caps_malloc(AVI_GRAY_FRAME_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!ctx.gray_frame) {
        ret = ESP_ERR_NO_MEM;
        ESP_LOGE(TAG, "gray frame alloc failed: %u bytes", AVI_GRAY_FRAME_BYTES);
        goto err_destroy_lcd;
    }
    ctx.gray_capacity = AVI_GRAY_FRAME_BYTES;

    /* ════════════════════════════════════════════════════════════════════════
     * 6. Initialise AVI player
     * ════════════════════════════════════════════════════════════════════════ */
    ctx.events = xEventGroupCreate();
    if (!ctx.events) {
        ret = ESP_ERR_NO_MEM;
        goto err_destroy_lcd;
    }

    avi_player_config_t player_cfg = {
        .buffer_size        = 64 * 1024,
        .video_cb           = video_frame_cb,
        .audio_cb           = audio_frame_cb,
        .audio_set_clock_cb = NULL,
        .avi_play_end_cb    = avi_end_cb,
        .priority           = 5,
        .coreID             = tskNO_AFFINITY,
        .user_data          = &ctx,
        .stack_size         = 8 * 1024,
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 1, 0)
        .stack_in_psram     = true,   /* OK: data source is PSRAM, not flash */
#endif
    };

    ret = avi_player_init(player_cfg, &player);
    ESP_GOTO_ON_ERROR(ret, err_delete_events, TAG, "avi_player_init failed");

    /* ════════════════════════════════════════════════════════════════════════
     * 7. Start playback (non-blocking – avi_player runs in its own task)
     * ════════════════════════════════════════════════════════════════════════ */
    st7305_gfx_clear(&ctx.gfx);
    st7305_gfx_refresh(&ctx.gfx);

    ESP_LOGI(TAG, "Starting AVI playback: %s", avi_path);
    ret = avi_player_play_from_memory(player, avi_data, avi_size);
    ESP_GOTO_ON_ERROR(ret, err_deinit_player, TAG, "playback start failed");

    /* Wait up to 10 minutes for end-of-file signal */
    xEventGroupWaitBits(ctx.events, AVI_EVT_DONE,
                        pdTRUE, pdFALSE, pdMS_TO_TICKS(10 * 60 * 1000));
    ESP_LOGI(TAG, "Playback finished");

    /* ════════════════════════════════════════════════════════════════════════
     * 8. Cleanup
     * ════════════════════════════════════════════════════════════════════════ */
err_deinit_player:
    avi_player_deinit(player);
err_delete_events:
    vEventGroupDelete(ctx.events);
err_destroy_lcd:
    st7305_gfx_destroy(&ctx.gfx);
err_free_avi:
    free(ctx.gray_frame);
    free(avi_data);
    return ret;
}
