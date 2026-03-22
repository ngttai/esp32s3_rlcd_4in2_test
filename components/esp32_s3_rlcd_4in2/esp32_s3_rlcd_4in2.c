/**
 * @file esp32_s3_rlcd_4in2.c
 * @brief Waveshare ESP32-S3-RLCD-4.2 Board Support Package Implementation
 */

#include "esp32_s3_rlcd_4in2.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/i2c_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7305.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "BSP_RLCD_4IN2";

// Global LCD handle (initialized by bsp_board_init)
static bsp_lcd_handle_t g_lcd_handle = {0};
static bool g_lcd_initialized = false;

/**
 * @brief Initialize LCD Display
 */
esp_err_t bsp_lcd_init(bsp_lcd_handle_t *lcd_handle)
{
    if (lcd_handle == NULL) {
        ESP_LOGE(TAG, "LCD handle is NULL");
        return ESP_ERR_INVALID_ARG;
    }

#ifdef CONFIG_BSP_LCD_ENABLED
    esp_err_t ret;

    ESP_LOGI(TAG, "Initializing LCD Display (ST7305 via esp_lcd driver)");

    // Initialize TE (Tearing Effect) pin as input
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BSP_LCD_TE),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ret = gpio_config(&io_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure LCD TE pin: %s", esp_err_to_name(ret));
        return ret;
    }

    // Configure SPI bus using ST7305 helper macro
    spi_bus_config_t buscfg = ST7305_PANEL_BUS_SPI_CONFIG(
        BSP_LCD_SCK,
        BSP_LCD_MOSI,
        BSP_LCD_WIDTH * BSP_LCD_HEIGHT / 8  // 1 bit per pixel for monochrome
    );

    ret = spi_bus_initialize(BSP_LCD_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "Failed to initialize SPI bus: %s", esp_err_to_name(ret));
        return ret;
    }

    // Attach LCD panel IO using ST7305 helper macro
    esp_lcd_panel_io_spi_config_t io_config = ST7305_PANEL_IO_SPI_CONFIG(
        BSP_LCD_CS,
        BSP_LCD_DC,
        BSP_LCD_PIXEL_CLOCK_HZ,
        NULL,  // No callback
        NULL   // No callback context
    );

    ret = esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)BSP_LCD_SPI_HOST, 
                                   &io_config, 
                                   &lcd_handle->io_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create LCD panel IO: %s", esp_err_to_name(ret));
        return ret;
    }

    // Create ST7305 panel with default initialization
    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = BSP_LCD_RST,
        .color_space = ESP_LCD_COLOR_SPACE_MONOCHROME,  // Required for ST7305 RLCD
        .bits_per_pixel = 1,  // 1-bit monochrome
    };

    ret = esp_lcd_new_panel_st7305(lcd_handle->io_handle, 
                                   &panel_config, 
                                   &lcd_handle->panel_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create ST7305 panel: %s", esp_err_to_name(ret));
        return ret;
    }

    // Reset and initialize the panel
    ret = esp_lcd_panel_reset(lcd_handle->panel_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to reset LCD panel: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = esp_lcd_panel_init(lcd_handle->panel_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to init LCD panel: %s", esp_err_to_name(ret));
        return ret;
    }

    // Turn on display
    ret = esp_lcd_panel_disp_on_off(lcd_handle->panel_handle, true);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to turn on LCD display: %s", esp_err_to_name(ret));
        return ret;
    }

    // Store LCD configuration
    lcd_handle->width = BSP_LCD_WIDTH;
    lcd_handle->height = BSP_LCD_HEIGHT;

    ESP_LOGI(TAG, "LCD initialized successfully (%dx%d) using esp_lcd_st7305 driver", 
             BSP_LCD_WIDTH, BSP_LCD_HEIGHT);
    return ESP_OK;
#else
    ESP_LOGW(TAG, "LCD is disabled in Kconfig");
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

/**
 * @brief Initialize I2C Bus
 */
esp_err_t bsp_i2c_init(bsp_i2c_handle_t *i2c_handle)
{
    if (i2c_handle == NULL) {
        ESP_LOGE(TAG, "I2C handle is NULL");
        return ESP_ERR_INVALID_ARG;
    }

#ifdef CONFIG_BSP_I2C_ENABLED
    esp_err_t ret;

    ESP_LOGI(TAG, "Initializing I2C Bus (SDA=%d, SCL=%d, Speed=%dHz)", 
             BSP_I2C_SDA, BSP_I2C_SCL, BSP_I2C_CLOCK_SPEED);

    // Configure I2C master bus
    i2c_master_bus_config_t i2c_bus_config = {
        .i2c_port = BSP_I2C_PORT,
        .sda_io_num = BSP_I2C_SDA,
        .scl_io_num = BSP_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };

    ret = i2c_new_master_bus(&i2c_bus_config, &i2c_handle->bus_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize I2C master bus: %s", esp_err_to_name(ret));
        return ret;
    }

    i2c_handle->clock_speed = BSP_I2C_CLOCK_SPEED;

    ESP_LOGI(TAG, "I2C bus initialized successfully");
    return ESP_OK;
#else
    ESP_LOGW(TAG, "I2C is disabled in Kconfig");
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

/**
 * @brief Initialize button GPIO
 */
esp_err_t bsp_button_init(void)
{
    esp_err_t ret;

    ESP_LOGI(TAG, "Initializing button GPIO");

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BSP_BUTTON_KEY),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    ret = gpio_config(&io_conf);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to configure button GPIO: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Button GPIO initialized successfully");
    return ESP_OK;
}

/**
 * @brief Read button state
 */
bool bsp_button_is_pressed(void)
{
    // Button is active LOW (pressed = 0)
    return (gpio_get_level(BSP_BUTTON_KEY) == 0);
}

/**
 * @brief Deinitialize LCD Display
 */
esp_err_t bsp_lcd_deinit(bsp_lcd_handle_t *lcd_handle)
{
    if (lcd_handle == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

#ifdef CONFIG_BSP_LCD_ENABLED
    esp_err_t ret;

    // Delete panel handle
    if (lcd_handle->panel_handle) {
        ret = esp_lcd_panel_del(lcd_handle->panel_handle);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to delete LCD panel: %s", esp_err_to_name(ret));
            return ret;
        }
        lcd_handle->panel_handle = NULL;
    }

    // Delete panel IO handle
    if (lcd_handle->io_handle) {
        ret = esp_lcd_panel_io_del(lcd_handle->io_handle);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to delete LCD panel IO: %s", esp_err_to_name(ret));
            return ret;
        }
        lcd_handle->io_handle = NULL;
    }

    // Free SPI bus
    ret = spi_bus_free(BSP_LCD_SPI_HOST);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "Failed to free SPI bus: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "LCD deinitialized");
    return ESP_OK;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

/**
 * @brief Deinitialize I2C Bus
 */
esp_err_t bsp_i2c_deinit(bsp_i2c_handle_t *i2c_handle)
{
    if (i2c_handle == NULL || i2c_handle->bus_handle == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

#ifdef CONFIG_BSP_I2C_ENABLED
    esp_err_t ret;

    ret = i2c_del_master_bus(i2c_handle->bus_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to delete I2C master bus: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "I2C bus deinitialized");
    return ESP_OK;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

/**
 * @brief Get LCD width
 */
uint16_t bsp_lcd_get_width(void)
{
    return BSP_LCD_WIDTH;
}

/**
 * @brief Get LCD height
 */
uint16_t bsp_lcd_get_height(void)
{
    return BSP_LCD_HEIGHT;
}

/**
 * @brief Get the LCD handle (only valid after bsp_board_init)
 */
bsp_lcd_handle_t* bsp_lcd_get_handle(void)
{
    if (!g_lcd_initialized) {
        ESP_LOGE(TAG, "LCD not initialized. Call bsp_board_init() first.");
        return NULL;
    }
    return &g_lcd_handle;
}

/**
 * @brief Initialize the entire board
 */
esp_err_t bsp_board_init(void)
{
    esp_err_t ret;

    ESP_LOGI(TAG, "Initializing %s board by %s (v%s)", 
             BSP_BOARD_NAME, BSP_BOARD_VENDOR, BSP_BOARD_VERSION);

#ifdef CONFIG_BSP_LCD_ENABLED
    ret = bsp_lcd_init(&g_lcd_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "LCD initialization failed: %s", esp_err_to_name(ret));
        return ret;
    }
    g_lcd_initialized = true;
#endif

#ifdef CONFIG_BSP_I2C_ENABLED
    static bsp_i2c_handle_t i2c_handle = {0};
    ret = bsp_i2c_init(&i2c_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C initialization failed: %s", esp_err_to_name(ret));
        return ret;
    }
#endif

    // Initialize button
    ret = bsp_button_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Button initialization failed: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "Board initialization complete");
    return ESP_OK;
}
