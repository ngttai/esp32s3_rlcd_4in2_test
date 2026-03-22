/**
 * @file esp32_s3_rlcd_4in2.h
 * @brief Waveshare ESP32-S3-RLCD-4.2 Board Support Package
 * 
 * This component provides hardware abstraction for the Waveshare ESP32-S3-RLCD-4.2 board.
 * 
 * Features:
 * - 4.2" Reflective LCD (RLCD) display with ST7305 driver (300x400 resolution)
 * - PCF85063 RTC (Real-Time Clock) via I2C
 * - SHTC3 Temperature & Humidity sensor via I2C
 * - ES7210 Audio ADC with dual microphones
 * - ES8311 Audio Codec
 * - 16MB Flash + 8MB PSRAM
 * 
 * Hardware Reference:
 * - Doc: https://docs.waveshare.com/ESP32-S3-RLCD-4.2
 * - GitHub: https://github.com/waveshareteam/ESP32-S3-RLCD-4.2
 */

#ifndef ESP32_S3_RLCD_4IN2_H
#define ESP32_S3_RLCD_4IN2_H

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/i2c_master.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Board version information
 */
#define BSP_BOARD_NAME          "ESP32-S3-RLCD-4.2"
#define BSP_BOARD_VENDOR        "Waveshare"
#define BSP_BOARD_VERSION       "1.0"

/**
 * @brief LCD Display Pins (ST7305 Driver - 4.2" RLCD)
 * Resolution: 300x400 (portrait) / 400x300 (landscape)
 * Interface: SPI
 */
#define BSP_LCD_DC              GPIO_NUM_5      // Data/Command pin
#define BSP_LCD_CS              GPIO_NUM_40     // Chip Select
#define BSP_LCD_SCK             GPIO_NUM_11     // SPI Clock
#define BSP_LCD_MOSI            GPIO_NUM_12     // SPI MOSI
#define BSP_LCD_RST             GPIO_NUM_41     // Reset pin
#define BSP_LCD_TE              GPIO_NUM_6      // Tearing Effect signal

// LCD Display Settings
// Note: Dimensions are configured via menuconfig (Component config → ESP LCD ST7305 Configuration)
// Landscape: 400x300, Portrait: 300x400
#ifdef CONFIG_LCD_ST7305_WIDTH
#define BSP_LCD_WIDTH           CONFIG_LCD_ST7305_WIDTH
#define BSP_LCD_HEIGHT          CONFIG_LCD_ST7305_HEIGHT
#else
#define BSP_LCD_WIDTH           400     // Default: landscape width
#define BSP_LCD_HEIGHT          300     // Default: landscape height
#endif
#define BSP_LCD_SPI_HOST        SPI2_HOST
#define BSP_LCD_PIXEL_CLOCK_HZ  (20 * 1000 * 1000)  // 20MHz
#define BSP_LCD_SPI_MODE        0

/**
 * @brief I2C Bus Pins
 * Shared bus for PCF85063 RTC and SHTC3 sensor
 */
#define BSP_I2C_SDA             GPIO_NUM_13
#define BSP_I2C_SCL             GPIO_NUM_14
#define BSP_I2C_PORT            I2C_NUM_0
#define BSP_I2C_CLOCK_SPEED     CONFIG_BSP_I2C_CLOCK_SPEED // Configurable via Kconfig

/**
 * @brief I2C Device Addresses
 */
#define BSP_PCF85063_ADDR       0x51    // RTC address
#define BSP_SHTC3_ADDR          0x70    // Temperature/Humidity sensor address

/**
 * @brief Button GPIO Pins
 */
#define BSP_BUTTON_KEY          GPIO_NUM_18     // Customizable function button
#define BSP_BUTTON_BOOT         GPIO_NUM_0      // BOOT button

/**
 * @brief I2S Audio Pins (ES7210 ADC + ES8311 Codec)
 * The board features dual microphones (ES7210) and speaker output (ES8311)
 * Interface: I2S (duplex mode for simultaneous record and playback)
 */
#define BSP_I2S_MCLK            GPIO_NUM_16     // Master clock
#define BSP_I2S_BCLK            GPIO_NUM_9      // Bit clock
#define BSP_I2S_WS              GPIO_NUM_45     // Word select (LRCK)
#define BSP_I2S_DOUT            GPIO_NUM_8      // Data out (to speaker via ES8311)
#define BSP_I2S_DIN             GPIO_NUM_10     // Data in (from microphones via ES7210)

// Audio codec I2C addresses (on same I2C bus as RTC/sensors)
#define BSP_ES7210_ADDR         0x40    // ES7210 ADC address (microphone input)
#define BSP_ES8311_ADDR         0x18    // ES8311 codec address (speaker output)

// Power amplifier enable pin
#define BSP_AUDIO_PA_PIN        GPIO_NUM_46     // Speaker PA enable (active high)

/**
 * @brief Battery ADC Pin
 * GPIO4 is connected to ADC1 Channel 3 for battery voltage measurement
 * Note: Use voltage divider (3:1 ratio) for reading battery voltage
 */
#define BSP_BAT_ADC_PIN         GPIO_NUM_4
#define BSP_BAT_ADC_UNIT        ADC_UNIT_1
#define BSP_BAT_ADC_CHANNEL     ADC_CHANNEL_3

/**
 * @brief RTC Interrupt Pin
 * Note: PCF85063 has interrupt capability, but pin assignment may vary
 * Check your schematic for the actual RTC INT connection
 */
#define BSP_RTC_INT_PIN         GPIO_NUM_15   // RTC interrupt (active low)

/**
 * @brief External Header 2x8 Pin Definitions
 * 16-pin expansion header with GPIO and communication interfaces
 * 
 * Pin Layout (2 rows x 8 columns):
 * Row 1 (odd pins):  1=3V3, 3=GND, 5=GPIO0, 7=GPIO1, 9=GPIO2, 11=GPIO3, 13=GPIO17, 15=GPIO18
 * Row 2 (even pins): 2=VBUS, 4=GND, 6=USB-N, 8=USB-P, 10=TX, 12=RX, 14=SDA, 16=SCL
 * 
 * Note: Power pins (3V3, VBUS, GND) and USB pins (D+, D-) are not defined as macros
 */
// GPIO pins
#define BSP_EXT_GPIO0           GPIO_NUM_0      // Pin 5 - BOOT button
#define BSP_EXT_GPIO1           GPIO_NUM_1      // Pin 7
#define BSP_EXT_GPIO2           GPIO_NUM_2      // Pin 9
#define BSP_EXT_GPIO3           GPIO_NUM_3      // Pin 11
#define BSP_EXT_GPIO17          GPIO_NUM_17     // Pin 13
#define BSP_EXT_GPIO18          GPIO_NUM_18     // Pin 15 - KEY button

// UART pins (using default UART0)
#define BSP_EXT_UART_TX         GPIO_NUM_43     // Pin 10 - UART TX
#define BSP_EXT_UART_RX         GPIO_NUM_44     // Pin 12 - UART RX

// I2C pins (shared with onboard devices)
#define BSP_EXT_I2C_SDA         BSP_I2C_SDA     // Pin 14 - Same as GPIO 13
#define BSP_EXT_I2C_SCL         BSP_I2C_SCL     // Pin 16 - Same as GPIO 14

/**
 * @brief TF Card (SD Card) Pins
 */
#define BSP_SD_CLK              GPIO_NUM_38
#define BSP_SD_CMD              GPIO_NUM_21
#define BSP_SD_D0               GPIO_NUM_39

/**
 * @brief BSP Handle types
 */
typedef struct {
    esp_lcd_panel_io_handle_t io_handle;  // LCD panel IO handle
    esp_lcd_panel_handle_t panel_handle;  // LCD panel handle (ST7305)
    uint16_t width;
    uint16_t height;
} bsp_lcd_handle_t;

typedef struct {
    i2c_master_bus_handle_t bus_handle;
    uint32_t clock_speed;
} bsp_i2c_handle_t;

/**
 * @brief Initialize the entire board
 * 
 * Initializes all enabled peripherals according to Kconfig settings.
 * 
 * @return ESP_OK on success
 */
esp_err_t bsp_board_init(void);

/**
 * @brief Initialize LCD Display
 * 
 * Initializes the 4.2" RLCD display with ST7305 driver.
 * Configures SPI interface and resets the display.
 * 
 * @param[out] lcd_handle Pointer to store LCD handle
 * @return ESP_OK on success
 */
esp_err_t bsp_lcd_init(bsp_lcd_handle_t *lcd_handle);

/**
 * @brief Initialize I2C Bus
 * 
 * Initializes the I2C master bus for RTC and temperature sensor.
 * 
 * @param[out] i2c_handle Pointer to store I2C handle
 * @return ESP_OK on success
 */
esp_err_t bsp_i2c_init(bsp_i2c_handle_t *i2c_handle);

/**
 * @brief Deinitialize LCD Display
 * 
 * @param lcd_handle LCD handle to deinitialize
 * @return ESP_OK on success
 */
esp_err_t bsp_lcd_deinit(bsp_lcd_handle_t *lcd_handle);

/**
 * @brief Deinitialize I2C Bus
 * 
 * @param i2c_handle I2C handle to deinitialize
 * @return ESP_OK on success
 */
esp_err_t bsp_i2c_deinit(bsp_i2c_handle_t *i2c_handle);

/**
 * @brief Get LCD width
 * 
 * @return LCD width in pixels
 */
uint16_t bsp_lcd_get_width(void);

/**
 * @brief Get LCD height
 * 
 * @return LCD height in pixels
 */
uint16_t bsp_lcd_get_height(void);

/**
 * @brief Get the LCD handle (initialized by bsp_board_init)
 * 
 * @return Pointer to LCD handle, or NULL if not initialized
 */
bsp_lcd_handle_t* bsp_lcd_get_handle(void);

/**
 * @brief Initialize button GPIO
 * 
 * Configures the KEY button as input with pull-up.
 * 
 * @return ESP_OK on success
 */
esp_err_t bsp_button_init(void);

/**
 * @brief Read button state
 * 
 * @return true if button is pressed, false otherwise
 */
bool bsp_button_is_pressed(void);

#ifdef __cplusplus
}
#endif

#endif /* ESP32_S3_RLCD_4IN2_H */
