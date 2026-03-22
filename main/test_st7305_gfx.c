/**
 * @file test_st7305_gfx.c
 * @brief ST7305 Graphics Functions Test
 * 
 * Demonstrates all graphics drawing functions:
 * - Pixel drawing
 * - Lines (horizontal, vertical, diagonal using Bresenham)
 * - Rectangles (outline and filled)
 * - Circles (outline and filled)
 * - Bitmap drawing
 * - Patterns
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_lcd_st7305_gfx.h"

static const char *TAG = "ST7305_GFX_TEST";

#ifdef CONFIG_LCD_ST7305_WIDTH
#define TEST_LCD_WIDTH  CONFIG_LCD_ST7305_WIDTH
#define TEST_LCD_HEIGHT CONFIG_LCD_ST7305_HEIGHT
#else
#define TEST_LCD_WIDTH  400
#define TEST_LCD_HEIGHT 300
#endif

#define TEST_LCD_SPI_HOST  SPI2_HOST
#define TEST_LCD_DC        GPIO_NUM_5
#define TEST_LCD_CS        GPIO_NUM_40
#define TEST_LCD_SCK       GPIO_NUM_11
#define TEST_LCD_MOSI      GPIO_NUM_12
#define TEST_LCD_RST       GPIO_NUM_41
#define TEST_LCD_PCLK_HZ   (20 * 1000 * 1000)

// Test function prototypes
static void test_clear_and_fill(st7305_gfx_t *gfx);
static void test_pixels(st7305_gfx_t *gfx);
static void test_lines(st7305_gfx_t *gfx);
static void test_rectangles(st7305_gfx_t *gfx);
static void test_circles(st7305_gfx_t *gfx);
static void test_patterns(st7305_gfx_t *gfx);
static void test_bitmap(st7305_gfx_t *gfx);
static void test_rotation_and_invert(st7305_gfx_t *gfx);
static void draw_rotation_reference_pattern(st7305_gfx_t *gfx);

/**
 * @brief Run all graphics tests
 */
void test_st7305_gfx_run_all(void)
{
    st7305_gfx_t gfx;
    st7305_gfx_io_config_t io_config = {
        .spi_host = TEST_LCD_SPI_HOST,
        .sclk_io_num = TEST_LCD_SCK,
        .mosi_io_num = TEST_LCD_MOSI,
        .cs_io_num = TEST_LCD_CS,
        .dc_io_num = TEST_LCD_DC,
        .rst_io_num = TEST_LCD_RST,
        .pclk_hz = TEST_LCD_PCLK_HZ,
        .spi_mode = 0,
        .width = TEST_LCD_WIDTH,
        .height = TEST_LCD_HEIGHT,
    };
    
    if (st7305_gfx_create(&io_config, &gfx) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create graphics context");
        return;
    }
    
    ESP_LOGI(TAG, "Graphics context created: %dx%d", gfx.width, gfx.height);
    
    // Run tests
    test_clear_and_fill(&gfx);
    test_pixels(&gfx);
    test_lines(&gfx);
    test_rectangles(&gfx);
    test_circles(&gfx);
    test_patterns(&gfx);
    test_bitmap(&gfx);
    test_rotation_and_invert(&gfx);
    
    // Cleanup
    st7305_gfx_destroy(&gfx);
    ESP_LOGI(TAG, "All graphics tests completed");
}

/**
 * @brief Test clear and fill operations
 */
static void test_clear_and_fill(st7305_gfx_t *gfx)
{
    ESP_LOGI(TAG, "Testing clear and fill...");
    
    // Clear display (white in this test setup)
    ESP_LOGI(TAG, "  Clearing display (white)...");
    st7305_gfx_clear(gfx);
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // Fill display (black in this test setup)
    ESP_LOGI(TAG, "  Filling display (black)...");
    st7305_gfx_fill(gfx);
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(1000));
    
    // Clear again
    st7305_gfx_clear(gfx);
}

/**
 * @brief Test pixel drawing
 */
static void test_pixels(st7305_gfx_t *gfx)
{
    ESP_LOGI(TAG, "Testing pixel drawing...");
    
    st7305_gfx_clear(gfx);
    
    // Draw random pixels
    ESP_LOGI(TAG, "  Drawing random pixels...");
    for (int i = 0; i < 1000; i++) {
        uint16_t x = esp_random() % gfx->width;
        uint16_t y = esp_random() % gfx->height;
        st7305_gfx_draw_pixel(gfx, x, y, 1);
    }
    
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(1500));
}

/**
 * @brief Test line drawing
 */
static void test_lines(st7305_gfx_t *gfx)
{
    ESP_LOGI(TAG, "Testing line drawing...");
    
    st7305_gfx_clear(gfx);
    
    // Horizontal lines
    ESP_LOGI(TAG, "  Drawing horizontal lines...");
    for (int y = 0; y < gfx->height; y += 20) {
        st7305_gfx_draw_hline(gfx, 0, y, gfx->width, 1);
    }
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(800));
    
    // Vertical lines
    ESP_LOGI(TAG, "  Drawing vertical lines...");
    st7305_gfx_clear(gfx);
    for (int x = 0; x < gfx->width; x += 20) {
        st7305_gfx_draw_vline(gfx, x, 0, gfx->height, 1);
    }
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(800));
    
    // Diagonal lines (Bresenham)
    ESP_LOGI(TAG, "  Drawing diagonal lines (Bresenham)...");
    st7305_gfx_clear(gfx);
    
    // Lines from corners to center
    uint16_t cx = gfx->width / 2;
    uint16_t cy = gfx->height / 2;
    st7305_gfx_draw_line(gfx, 0, 0, cx, cy, 1);
    st7305_gfx_draw_line(gfx, gfx->width - 1, 0, cx, cy, 1);
    st7305_gfx_draw_line(gfx, 0, gfx->height - 1, cx, cy, 1);
    st7305_gfx_draw_line(gfx, gfx->width - 1, gfx->height - 1, cx, cy, 1);
    
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(800));
}

/**
 * @brief Test rectangle drawing
 */
static void test_rectangles(st7305_gfx_t *gfx)
{
    ESP_LOGI(TAG, "Testing rectangle drawing...");
    
    st7305_gfx_clear(gfx);
    
    // Rectangle outlines
    ESP_LOGI(TAG, "  Drawing rectangle outlines...");
    st7305_gfx_draw_rect(gfx, 10, 10, 100, 80, 1);
    st7305_gfx_draw_rect(gfx, 150, 50, 120, 100, 1);
    st7305_gfx_draw_rect(gfx, 280, 20, 100, 150, 1);
    
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(800));
    
    // Filled rectangles
    ESP_LOGI(TAG, "  Drawing filled rectangles...");
    st7305_gfx_clear(gfx);
    
    st7305_gfx_draw_filled_rect(gfx, 20, 30, 80, 60, 1);
    st7305_gfx_draw_filled_rect(gfx, 150, 80, 100, 70, 1);
    st7305_gfx_draw_filled_rect(gfx, 280, 50, 90, 120, 1);
    
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(800));
}

/**
 * @brief Test circle drawing
 */
static void test_circles(st7305_gfx_t *gfx)
{
    ESP_LOGI(TAG, "Testing circle drawing...");
    
    st7305_gfx_clear(gfx);
    
    // Circle outlines
    ESP_LOGI(TAG, "  Drawing circle outlines...");
    st7305_gfx_draw_circle(gfx, 60, 60, 30, 1);
    st7305_gfx_draw_circle(gfx, 200, 100, 50, 1);
    st7305_gfx_draw_circle(gfx, 320, 80, 40, 1);
    
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(800));
    
    // Filled circles
    ESP_LOGI(TAG, "  Drawing filled circles...");
    st7305_gfx_clear(gfx);
    
    st7305_gfx_draw_filled_circle(gfx, 80, 80, 35, 1);
    st7305_gfx_draw_filled_circle(gfx, 200, 120, 45, 1);
    st7305_gfx_draw_filled_circle(gfx, 320, 100, 38, 1);
    
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(800));
}

/**
 * @brief Test fill patterns
 */
static void test_patterns(st7305_gfx_t *gfx)
{
    ESP_LOGI(TAG, "Testing fill patterns...");
    
    // Pattern 0 appears white in this test setup
    ESP_LOGI(TAG, "  Pattern: white...");
    st7305_gfx_fill_pattern(gfx, 0, 0, gfx->width, gfx->height, 0);
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(600));
    
    // Pattern 1 appears black in this test setup
    ESP_LOGI(TAG, "  Pattern: black...");
    st7305_gfx_fill_pattern(gfx, 0, 0, gfx->width, gfx->height, 1);
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(600));
    
    // Checkerboard pattern
    ESP_LOGI(TAG, "  Pattern: checkerboard...");
    st7305_gfx_fill_pattern(gfx, 0, 0, gfx->width, gfx->height, 2);
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(600));
    
    // Vertical stripes
    ESP_LOGI(TAG, "  Pattern: vertical stripes...");
    st7305_gfx_fill_pattern(gfx, 0, 0, gfx->width, gfx->height, 3);
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(600));
    
    // Horizontal stripes
    ESP_LOGI(TAG, "  Pattern: horizontal stripes...");
    st7305_gfx_fill_pattern(gfx, 0, 0, gfx->width, gfx->height, 4);
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(600));
}

/**
 * @brief Test bitmap drawing
 * 
 * Creates a simple 8x8 pixel bitmap pattern
 */
static void test_bitmap(st7305_gfx_t *gfx)
{
    ESP_LOGI(TAG, "Testing bitmap drawing...");
    
    // 8x8 bitmap: smiley face pattern
    const uint8_t bitmap_8x8[] = {
        0x3C,  // 0  0011 1100  -- 2 rows
        0x42,  // 1  0100 0010
        0x89,  // 2  1000 1001
        0x89,  // 3  1000 1001
        0x82,  // 4  1000 0010
        0x44,  // 5  0100 0100
        0x3C,  // 6  0011 1100
        0x00,  // 7  0000 0000
    };
    
    st7305_gfx_clear(gfx);
    
    // Draw bitmap multiple times at different scales
    ESP_LOGI(TAG, "  Drawing 8x8 bitmap pattern...");
    
    // Draw original size
    st7305_gfx_draw_bitmap(gfx, 50, 50, 8, 8, bitmap_8x8, 1);
    
    // Draw larger version by drawing multiple times (upscaled)
    for (int by = 0; by < 8; by++) {
        for (int bx = 0; bx < 8; bx++) {
            uint32_t pixel_idx = by * 8 + bx;
            uint32_t byte_idx = pixel_idx / 8;
            uint8_t bit_idx = 7 - (pixel_idx % 8);
            uint8_t pixel_val = (bitmap_8x8[byte_idx] >> bit_idx) & 1;
            
            if (pixel_val) {
                // Draw 4x4 pixel block for upscaling
                st7305_gfx_draw_filled_rect(gfx, 200 + bx*4, 100 + by*4, 4, 4, 1);
            }
        }
    }
    
    st7305_gfx_refresh(gfx);
    vTaskDelay(pdMS_TO_TICKS(1000));
}

static void test_rotation_and_invert(st7305_gfx_t *gfx)
{
    ESP_LOGI(TAG, "Testing rotation and invert...");

    for (uint8_t rotation = 0; rotation < 4; rotation++) {
        ESP_LOGI(TAG, "  Rotation %u...", rotation);
        st7305_gfx_set_rotation(gfx, rotation);
        st7305_gfx_clear(gfx);

        draw_rotation_reference_pattern(gfx);

        st7305_gfx_refresh(gfx);
        vTaskDelay(pdMS_TO_TICKS(1200));
    }

    ESP_LOGI(TAG, "  Invert on...");
    st7305_gfx_set_rotation(gfx, 0);
    st7305_gfx_clear(gfx);
    st7305_gfx_draw_filled_rect(gfx, 40, 40, 120, 80, 1);
    st7305_gfx_draw_circle(gfx, gfx->width / 2, gfx->height / 2, 45, 1);
    st7305_gfx_refresh(gfx);
    st7305_gfx_set_invert(gfx, true);
    vTaskDelay(pdMS_TO_TICKS(1000));

    ESP_LOGI(TAG, "  Invert off...");
    st7305_gfx_set_invert(gfx, false);
    vTaskDelay(pdMS_TO_TICKS(1000));
}

static void draw_rotation_reference_pattern(st7305_gfx_t *gfx)
{
    uint16_t right = gfx->width - 1;
    uint16_t bottom = gfx->height - 1;
    uint16_t center_x = gfx->width / 2;
    uint16_t center_y = gfx->height / 2;

    // Outer border
    st7305_gfx_draw_rect(gfx, 2, 2, gfx->width - 4, gfx->height - 4, 1);

    // Heavy top banner and left rail create a clear "up-left" reference.
    st7305_gfx_draw_filled_rect(gfx, 8, 8, gfx->width / 2, 14, 1);
    st7305_gfx_draw_filled_rect(gfx, 8, 8, 12, gfx->height / 2, 1);

    // Distinct markers at each logical corner.
    st7305_gfx_draw_filled_rect(gfx, 26, 30, 24, 24, 1);
    st7305_gfx_draw_rect(gfx, right - 58, 26, 34, 34, 1);
    st7305_gfx_draw_line(gfx, 26, bottom - 54, 58, bottom - 22, 1);
    st7305_gfx_draw_line(gfx, 58, bottom - 54, 26, bottom - 22, 1);
    st7305_gfx_draw_circle(gfx, right - 42, bottom - 38, 18, 1);
    st7305_gfx_draw_filled_circle(gfx, right - 42, bottom - 38, 6, 1);

    // Right-pointing arrow near the center to show orientation immediately.
    st7305_gfx_draw_hline(gfx, center_x - 70, center_y, 90, 1);
    st7305_gfx_draw_line(gfx, center_x + 20, center_y, center_x - 5, center_y - 18, 1);
    st7305_gfx_draw_line(gfx, center_x + 20, center_y, center_x - 5, center_y + 18, 1);

    // Uneven bottom ticks make mirrored orientation easy to spot.
    st7305_gfx_draw_filled_rect(gfx, center_x - 70, bottom - 18, 10, 10, 1);
    st7305_gfx_draw_filled_rect(gfx, center_x - 40, bottom - 24, 10, 16, 1);
    st7305_gfx_draw_filled_rect(gfx, center_x + 5, bottom - 30, 10, 22, 1);

    // Small offset circle avoids the pattern looking symmetric around the center.
    st7305_gfx_draw_circle(gfx, center_x - 40, center_y - 36, 12, 1);
}
