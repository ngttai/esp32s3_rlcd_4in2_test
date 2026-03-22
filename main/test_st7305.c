/**
 * @file test_st7305.c
 * @brief Direct ST7305 LCD Driver Internal API Test
 *
 * This test directly uses the esp_lcd_st7305 driver API to test
 * all internal functions including panel operations.
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "esp_lcd_st7305.h"

static const char *TAG = "ST7305_TEST";

// Pin definitions for Waveshare ESP32-S3-RLCD-4.2
#define LCD_DC GPIO_NUM_5
#define LCD_CS GPIO_NUM_40
#define LCD_SCK GPIO_NUM_11
#define LCD_MOSI GPIO_NUM_12
#define LCD_RST GPIO_NUM_41

// Waveshare ESP32-S3-RLCD-4.2 resolution (landscape: 400 wide x 300 tall)
#define LCD_WIDTH LCD_ST7305_WIDTH
#define LCD_HEIGHT LCD_ST7305_HEIGHT
#define LCD_PIXEL_CLOCK_HZ (40 * 1000 * 1000) // 40 MHz (increased from 20 MHz)

// Visible color definitions for this test setup with display inversion OFF:
// 0 = white on the panel, 1 = black on the panel.
#define COLOR_BLACK 0xFF // All bits 1
#define COLOR_WHITE 0x00 // All bits 0

void test_draw_bitmap(esp_lcd_panel_handle_t panel)
{
    ESP_LOGI(TAG, "Testing draw bitmap (1-bit monochrome)...");

    // Allocate full screen buffer (total_pixels / 8 bytes)
    // Landscape (400×300): 120,000 pixels / 8 = 15,000 bytes
    // Portrait (300×400): 120,000 pixels / 8 = 15,000 bytes
    size_t buffer_size = (LCD_WIDTH * LCD_HEIGHT) / 8;
    uint8_t *buffer = malloc(buffer_size);
    if (buffer == NULL)
    {
        ESP_LOGE(TAG, "Failed to allocate buffer");
        return;
    }

    ESP_LOGI(TAG, "  Buffer: %zu bytes (%dx%d @ 1bpp)", buffer_size, LCD_WIDTH, LCD_HEIGHT);

    // Fill screen with white (all bits set to 0)
    ESP_LOGI(TAG, "  Drawing WHITE screen...");
    memset(buffer, COLOR_WHITE, buffer_size);
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Fill screen with black (all bits set to 1)
    ESP_LOGI(TAG, "  Drawing BLACK screen...");
    memset(buffer, COLOR_BLACK, buffer_size);
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Draw vertical stripes (20 pixels wide)
    ESP_LOGI(TAG, "  Drawing vertical stripes...");
    for (int y = 0; y < LCD_HEIGHT; y++)
    {
        for (int x = 0; x < LCD_WIDTH; x++)
        {
            uint32_t pixel_idx = y * LCD_WIDTH + x;
            uint32_t byte_idx = pixel_idx / 8;
            uint8_t bit_idx = 7 - (pixel_idx % 8);

            if (((x / 20) % 2) == 0)
            {
                buffer[byte_idx] |= (1 << bit_idx);
            }
            else
            {
                buffer[byte_idx] &= ~(1 << bit_idx);
            }
        }
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Draw horizontal stripes (20 pixels high)
    ESP_LOGI(TAG, "  Drawing horizontal stripes...");
    for (int y = 0; y < LCD_HEIGHT; y++)
    {
        for (int x = 0; x < LCD_WIDTH; x++)
        {
            uint32_t pixel_idx = y * LCD_WIDTH + x;
            uint32_t byte_idx = pixel_idx / 8;
            uint8_t bit_idx = 7 - (pixel_idx % 8);

            if (((y / 20) % 2) == 0)
            {
                buffer[byte_idx] |= (1 << bit_idx);
            }
            else
            {
                buffer[byte_idx] &= ~(1 << bit_idx);
            }
        }
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Draw checkerboard pattern (20x20 squares)
    ESP_LOGI(TAG, "  Drawing checkerboard pattern...");
    for (int y = 0; y < LCD_HEIGHT; y++)
    {
        for (int x = 0; x < LCD_WIDTH; x++)
        {
            uint32_t pixel_idx = y * LCD_WIDTH + x;
            uint32_t byte_idx = pixel_idx / 8;
            uint8_t bit_idx = 7 - (pixel_idx % 8);

            int square_x = x / 20;
            int square_y = y / 20;

            if (((square_x + square_y) % 2) == 0)
            {
                buffer[byte_idx] |= (1 << bit_idx);
            }
            else
            {
                buffer[byte_idx] &= ~(1 << bit_idx);
            }
        }
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Draw diagonal stripes (top-left to bottom-right)
    ESP_LOGI(TAG, "  Drawing diagonal stripes...");
    memset(buffer, COLOR_WHITE, buffer_size);
    for (int y = 0; y < LCD_HEIGHT; y++)
    {
        for (int x = 0; x < LCD_WIDTH; x++)
        {
            uint32_t pixel_idx = y * LCD_WIDTH + x;
            uint32_t byte_idx = pixel_idx / 8;
            uint8_t bit_idx = 7 - (pixel_idx % 8);

            if (((x + y) / 30) % 2 == 0)
            {
                buffer[byte_idx] |= (1 << bit_idx);
            }
        }
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Draw border frame (10 pixels thick)
    ESP_LOGI(TAG, "  Drawing border frame...");
    memset(buffer, COLOR_WHITE, buffer_size);
    for (int y = 0; y < LCD_HEIGHT; y++)
    {
        for (int x = 0; x < LCD_WIDTH; x++)
        {
            if (x < 10 || x >= LCD_WIDTH - 10 || y < 10 || y >= LCD_HEIGHT - 10)
            {
                uint32_t pixel_idx = y * LCD_WIDTH + x;
                uint32_t byte_idx = pixel_idx / 8;
                uint8_t bit_idx = 7 - (pixel_idx % 8);
                buffer[byte_idx] |= (1 << bit_idx);
            }
        }
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Draw grid pattern (40 pixel squares with 2 pixel lines)
    ESP_LOGI(TAG, "  Drawing grid pattern...");
    memset(buffer, COLOR_WHITE, buffer_size);
    for (int y = 0; y < LCD_HEIGHT; y++)
    {
        for (int x = 0; x < LCD_WIDTH; x++)
        {
            if ((x % 40) < 2 || (y % 40) < 2)
            {
                uint32_t pixel_idx = y * LCD_WIDTH + x;
                uint32_t byte_idx = pixel_idx / 8;
                uint8_t bit_idx = 7 - (pixel_idx % 8);
                buffer[byte_idx] |= (1 << bit_idx);
            }
        }
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Draw concentric rectangles
    ESP_LOGI(TAG, "  Drawing concentric rectangles...");
    memset(buffer, COLOR_WHITE, buffer_size);
    for (int i = 0; i < 10; i++)
    {
        int margin = i * 15;
        for (int y = margin; y < LCD_HEIGHT - margin; y++)
        {
            for (int x = margin; x < LCD_WIDTH - margin; x++)
            {
                if (y == margin || y == LCD_HEIGHT - margin - 1 ||
                    x == margin || x == LCD_WIDTH - margin - 1)
                {
                    uint32_t pixel_idx = y * LCD_WIDTH + x;
                    uint32_t byte_idx = pixel_idx / 8;
                    uint8_t bit_idx = 7 - (pixel_idx % 8);
                    buffer[byte_idx] |= (1 << bit_idx);
                }
            }
        }
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Draw cross pattern (center lines)
    ESP_LOGI(TAG, "  Drawing cross pattern...");
    memset(buffer, COLOR_WHITE, buffer_size);
    int center_x = LCD_WIDTH / 2;
    int center_y = LCD_HEIGHT / 2;
    for (int y = 0; y < LCD_HEIGHT; y++)
    {
        for (int x = 0; x < LCD_WIDTH; x++)
        {
            if ((x >= center_x - 5 && x <= center_x + 5) ||
                (y >= center_y - 5 && y <= center_y + 5))
            {
                uint32_t pixel_idx = y * LCD_WIDTH + x;
                uint32_t byte_idx = pixel_idx / 8;
                uint8_t bit_idx = 7 - (pixel_idx % 8);
                buffer[byte_idx] |= (1 << bit_idx);
            }
        }
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Draw dithered gradient pattern (horizontal)
    ESP_LOGI(TAG, "  Drawing dithered gradient...");
    memset(buffer, COLOR_WHITE, buffer_size);
    for (int y = 0; y < LCD_HEIGHT; y++)
    {
        for (int x = 0; x < LCD_WIDTH; x++)
        {
            // Create gradient effect using dithering
            int threshold = (x * 100) / LCD_WIDTH;
            int dither = ((x % 4) * 25 + (y % 4) * 25);

            if (dither < threshold)
            {
                uint32_t pixel_idx = y * LCD_WIDTH + x;
                uint32_t byte_idx = pixel_idx / 8;
                uint8_t bit_idx = 7 - (pixel_idx % 8);
                buffer[byte_idx] |= (1 << bit_idx);
            }
        }
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Draw corner triangles
    ESP_LOGI(TAG, "  Drawing corner triangles...");
    memset(buffer, COLOR_WHITE, buffer_size);
    for (int y = 0; y < LCD_HEIGHT; y++)
    {
        for (int x = 0; x < LCD_WIDTH; x++)
        {
            bool draw = false;
            // Top-left triangle
            if (x + y < 100)
                draw = true;
            // Top-right triangle
            if ((LCD_WIDTH - x) + y < 100)
                draw = true;
            // Bottom-left triangle
            if (x + (LCD_HEIGHT - y) < 100)
                draw = true;
            // Bottom-right triangle
            if ((LCD_WIDTH - x) + (LCD_HEIGHT - y) < 100)
                draw = true;

            if (draw)
            {
                uint32_t pixel_idx = y * LCD_WIDTH + x;
                uint32_t byte_idx = pixel_idx / 8;
                uint8_t bit_idx = 7 - (pixel_idx % 8);
                buffer[byte_idx] |= (1 << bit_idx);
            }
        }
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    // Draw random pattern
    ESP_LOGI(TAG, "  Drawing random pattern...");
    for (size_t i = 0; i < buffer_size; i++)
    {
        buffer[i] = (uint8_t)esp_random();
    }
    esp_lcd_panel_draw_bitmap(panel, 0, 0, LCD_WIDTH, LCD_HEIGHT, buffer);
    esp_lcd_st7305_refresh(panel);
    vTaskDelay(pdMS_TO_TICKS(1000));

    free(buffer);
    ESP_LOGI(TAG, "✓ Draw bitmap successful");
    vTaskDelay(pdMS_TO_TICKS(2000));
}

/**
 * @brief Initialize ST7305 LCD directly
 *
 * Note: swap_xy and mirror settings can be configured before calling init()
 * to ensure LUT is built with correct orientation/transforms from the start.
 */
esp_lcd_panel_handle_t test_st7305_init(void)
{
    ESP_LOGI(TAG, "Initializing ST7305 LCD driver...");

    // Configure SPI bus (handle case where it might already be initialized)
    spi_bus_config_t buscfg = ST7305_PANEL_BUS_SPI_CONFIG(LCD_SCK, LCD_MOSI, LCD_WIDTH * LCD_HEIGHT * 2);
    esp_err_t ret = spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (ret == ESP_ERR_INVALID_STATE)
    {
        ESP_LOGW(TAG, "SPI bus already initialized, reusing existing bus");
    }
    else
    {
        ESP_ERROR_CHECK(ret);
    }

    // Configure panel IO
    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = ST7305_PANEL_IO_SPI_CONFIG(LCD_CS, LCD_DC, LCD_PIXEL_CLOCK_HZ, NULL, NULL);
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &io_config, &io_handle));

    // Configure panel device
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = LCD_RST,
        .color_space = ESP_LCD_COLOR_SPACE_MONOCHROME,
        .bits_per_pixel = 1,
        .flags = {
            .reset_active_high = 0,
        },
        .vendor_config = NULL,
    };

    // Create ST7305 panel
    esp_lcd_panel_handle_t panel_handle = NULL;
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7305(io_handle, &panel_config, &panel_handle));

    // Optional: Set orientation/mirror before init() for Algorithm 3 LUT optimization
    // esp_lcd_panel_swap_xy(panel_handle, false);  // Landscape (default)
    // esp_lcd_panel_mirror(panel_handle, false, false);  // No mirror (default)

    ESP_LOGI(TAG, "✓ ST7305 LCD driver initialized");
    return panel_handle;
}

/**
 * @brief Run ST7305 bitmap drawing tests with different configurations
 *
 * Simplified test sequence:
 * st7305_init -> reset -> config (invert/mirror/swap_xy) -> init -> disp_on -> test_draw_bitmap -> disp_off -> deinit
 */
void test_st7305_run_all_tests(void)
{
    ESP_LOGI(TAG, "=================================================");
    ESP_LOGI(TAG, "  ST7305 LCD Tests");
    ESP_LOGI(TAG, "  Sequence: init_test -> reset -> config -> panel_init -> draw_bitmap");
    ESP_LOGI(TAG, "=================================================");

    esp_lcd_panel_handle_t panel;

    // Test 1: Default settings (no invert, no mirror, landscape)
    ESP_LOGI(TAG, "[Test 1] Default Settings (Landscape, Normal)");
    panel = test_st7305_init();                // Create panel (once)
    esp_lcd_panel_reset(panel);                // Reset hardware
    esp_lcd_panel_mirror(panel, false, false); // Mirror OFF
    esp_lcd_panel_swap_xy(panel, false);       // Landscape mode (400×300)
    esp_lcd_panel_init(panel);                 // Initialize hardware & build LUT
    esp_lcd_panel_invert_color(panel, false);  // Invert OFF (apply after init)
    esp_lcd_panel_disp_on_off(panel, true);    // Display ON
    test_draw_bitmap(panel);                   // Draw bitmap test patterns

    ESP_LOGI(TAG, "=================================================");
    ESP_LOGI(TAG, "  All tests completed successfully!");
    ESP_LOGI(TAG, "=================================================");

    ESP_LOGI(TAG, "Entering continuous test loop (reusing same panel)...");
    while (1)
    {
        ESP_LOGI(TAG, "\n--- Starting new test cycle ---");

        // Just redraw without reinitializing everything
        test_draw_bitmap(panel);
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}
