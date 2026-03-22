# ESP32-S3-RLCD-4.2 Board Support Package

This is an ESP-IDF component for the **Waveshare ESP32-S3-RLCD-4.2** development board.

## Board Overview

The ESP32-S3-RLCD-4.2 is a fully reflective screen AIoT development board based on ESP32-S3, featuring:

- **MCU**: ESP32-S3-WROOM-1-N16R8 (240MHz dual-core, 16MB Flash, 8MB PSRAM)
- **Display**: 4.2" RLCD (Reflective LCD) with ST7305 driver, 300×400 resolution
- **RTC**: PCF85063 real-time clock with battery backup
- **Sensors**: SHTC3 high-precision temperature & humidity sensor
- **Audio**: ES7210 ADC + ES8311 codec with dual microphones and speaker interface
- **Connectivity**: 2.4GHz Wi-Fi and Bluetooth 5 (LE)
- **Storage**: TF card slot for external storage
- **Power**: 18650 battery holder with charge/discharge management
- **Expansion**: 2×8 pin 2.54mm headers for GPIO access

## Features

This BSP component provides:

✅ LCD display initialization using **esp_lcd_st7305** driver  
✅ I2C bus initialization for RTC and sensors  
✅ GPIO button support  
✅ Configurable via Kconfig  
✅ Hardware pin definitions  
✅ Board info and dimensions  
✅ esp_lcd API integration for display control  

## Display Driver

This BSP uses the **esp_lcd_st7305** component for display control, which provides:

- Comprehensive ST7305 RLCD initialization (based on Waveshare reference implementation)
- Monochrome (1-bit per pixel) display support
- Standard esp_lcd API for drawing operations
- Optimized voltage control and timing for RLCD displays
- Support for custom initialization sequences

The display is accessible via standard `esp_lcd` APIs:
- `esp_lcd_panel_draw_bitmap()` - Draw pixel data to display
- `esp_lcd_panel_mirror()` - Mirror display orientation
- `esp_lcd_panel_swap_xy()` - Swap X/Y coordinates
- `esp_lcd_panel_invert_color()` - Invert display colors
- `esp_lcd_panel_disp_on_off()` - Turn display on/off  

## Hardware Pin Definitions

### LCD Display (ST7305 - 4.2" RLCD)
| Function | GPIO | Description |
|----------|------|-------------|
| DC | GPIO 5 | Data/Command select |
| CS | GPIO 40 | SPI Chip Select |
| SCK | GPIO 11 | SPI Clock |
| MOSI | GPIO 12 | SPI MOSI |
| RST | GPIO 41 | Reset |
| TE | GPIO 6 | Tearing Effect signal |

**Display Resolution**: 300×400 (portrait) / 400×300 (landscape)  
**Interface**: SPI (up to 20MHz)

### I2C Bus (Sensors & RTC)
| Function | GPIO | Description |
|----------|------|-------------|
| SDA | GPIO 13 | I2C Data line |
| SCL | GPIO 14 | I2C Clock line |

**Devices on I2C bus**:
- PCF85063 RTC (0x51)
- SHTC3 Temperature & Humidity Sensor (0x70)
- ES7210 Audio ADC (0x40)
- ES8311 Audio Codec (0x18)

### Buttons
| Button | GPIO | Description |
|--------|------|-------------|
| KEY | GPIO 18 | Customizable function button |
| BOOT | GPIO 0 | Boot mode button |

### Battery Monitoring
| Function | GPIO | ADC Channel | Description |
|----------|------|-------------|-------------|
| Battery Voltage | GPIO 4 | ADC1_CH3 | Battery voltage input (use 3:1 divider) |

**Note**: Battery voltage measurement requires proper voltage divider circuit (typically 3:1 ratio). Calibrate against known battery voltages for accurate readings.

### RTC Interrupt (Optional)
The PCF85063 RTC supports interrupt output for alarms and timekeeping. Check your board schematic for actual connection. Common implementations don't have this pin exposed on ESP32-S3-RLCD-4.2 boards.

### External Header 2x8 (Expansion Connector)
16-pin expansion header providing access to power, USB, GPIOs, UART, and I2C.

| Pin | Signal | Pin | Signal |
|-----|--------|-----|--------|
| 1 | 3V3 | 2 | VBUS (5V) |
| 3 | GND | 4 | GND |
| 5 | GPIO 0 (BOOT) | 6 | USB D- |
| 7 | GPIO 1 | 8 | USB D+ |
| 9 | GPIO 2 | 10 | UART TX (GPIO 43) |
| 11 | GPIO 3 | 12 | UART RX (GPIO 44) |
| 13 | GPIO 17 | 14 | SDA (GPIO 13) |
| 15 | GPIO 18 (KEY) | 16 | SCL (GPIO 14) |

**Notes**:
- I2C pins (SDA/SCL) are shared with onboard devices (RTC, sensors, audio codecs)
- UART pins use default UART0 (TX=GPIO43, RX=GPIO44)
- USB pins provide direct USB D+/D- access
- GPIO 0 and GPIO 18 are also connected to BOOT and KEY buttons respectively

### Audio (ES7210 + ES8311)
Audio functionality requires additional implementation. Refer to Waveshare's official examples for audio codec setup.

### TF Card Slot
| Function | GPIO |
|----------|------|
| CLK | GPIO 38 |
| CMD | GPIO 21 |
| D0 | GPIO 39 |

## Installation

1. Copy this component to your project's `components` directory:
   ```bash
   cp -r esp32_s3_rlcd_4in2 <your_project>/components/
   ```

2. Include the header in your code:
   ```c
   #include "esp32_s3_rlcd_4in2.h"
   ```

3. Configure the component via `idf.py menuconfig`:
   ```
   Component config → ESP32-S3-RLCD-4.2 Board Configuration
   ```

## Usage Example

### Basic Board Initialization

```c
#include "esp32_s3_rlcd_4in2.h"
#include "esp_log.h"

static const char *TAG = "main";

void app_main(void)
{
    // Initialize the entire board (LCD, I2C, buttons)
    esp_err_t ret = bsp_board_init();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Board initialization failed!");
        return;
    }

    ESP_LOGI(TAG, "Board initialized successfully");
    ESP_LOGI(TAG, "LCD size: %dx%d", bsp_lcd_get_width(), bsp_lcd_get_height());

    // Check button state
    while (1) {
        if (bsp_button_is_pressed()) {
            ESP_LOGI(TAG, "Button pressed!");
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
```

### Manual LCD Initialization

```c
#include "esp32_s3_rlcd_4in2.h"
#include "esp_lcd_panel_ops.h"

void app_main(void)
{
    bsp_lcd_handle_t lcd_handle = {0};
    
    // Initialize LCD display (uses esp_lcd_st7305 driver)
    esp_err_t ret = bsp_lcd_init(&lcd_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "LCD init failed");
        return;
    }

    ESP_LOGI(TAG, "LCD initialized: %dx%d", 
             lcd_handle.width, lcd_handle.height);

    // Use esp_lcd APIs for display operations
    // Example: Turn display on/off
    esp_lcd_panel_disp_on_off(lcd_handle.panel_handle, true);
    
    // Example: Draw bitmap to display (monochrome, 1-bit per pixel)
    // uint8_t bitmap[BSP_LCD_WIDTH * BSP_LCD_HEIGHT / 8] = {0};
    // esp_lcd_panel_draw_bitmap(lcd_handle.panel_handle, 0, 0, 
    //                          BSP_LCD_WIDTH, BSP_LCD_HEIGHT, bitmap);

    // Cleanup when done
    bsp_lcd_deinit(&lcd_handle);
}
```

### I2C Bus Initialization

```c
#include "esp32_s3_rlcd_4in2.h"

void app_main(void)
{
    bsp_i2c_handle_t i2c_handle = {0};
    
    // Initialize I2C bus
    esp_err_t ret = bsp_i2c_init(&i2c_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2C init failed");
        return;
    }

    // Use i2c_handle.bus_handle to add I2C devices
    // Example: Add PCF85063 RTC device
    i2c_device_config_t rtc_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BSP_PCF85063_ADDR,
        .scl_speed_hz = BSP_I2C_CLOCK_SPEED,
    };
    
    i2c_master_dev_handle_t rtc_dev;
    ret = i2c_master_bus_add_device(i2c_handle.bus_handle, &rtc_cfg, &rtc_dev);
    // ...

    // Cleanup
    bsp_i2c_deinit(&i2c_handle);
}
```

## Configuration

The component can be configured via menuconfig:

```
idf.py menuconfig
→ Component config
  → ESP32-S3-RLCD-4.2 Board Configuration
```

### Available Options

| Option | Default | Description |
|--------|---------|-------------|
| BSP_LCD_ENABLED | Yes | Enable LCD display |
| BSP_I2C_ENABLED | Yes | Enable I2C bus |
| BSP_RTC_ENABLED | Yes | Enable PCF85063 RTC |
| BSP_TEMP_SENSOR_ENABLED | Yes | Enable SHTC3 sensor |
| BSP_I2C_CLOCK_SPEED | 400000 | I2C clock speed (Hz) |

## API Reference

### Initialization Functions

- `esp_err_t bsp_board_init(void)` - Initialize all board peripherals
- `esp_err_t bsp_lcd_init(bsp_lcd_handle_t *lcd_handle)` - Initialize LCD only
- `esp_err_t bsp_i2c_init(bsp_i2c_handle_t *i2c_handle)` - Initialize I2C only
- `esp_err_t bsp_button_init(void)` - Initialize buttons

### Deinitialization Functions

- `esp_err_t bsp_lcd_deinit(bsp_lcd_handle_t *lcd_handle)` - Deinitialize LCD
- `esp_err_t bsp_i2c_deinit(bsp_i2c_handle_t *i2c_handle)` - Deinitialize I2C

### Utility Functions

- `uint16_t bsp_lcd_get_width(void)` - Get LCD width
- `uint16_t bsp_lcd_get_height(void)` - Get LCD height
- `bool bsp_button_is_pressed(void)` - Check button state

## Dependencies

This component requires:
- ESP-IDF v5.0 or later
- `driver` component (SPI, I2C, GPIO)
- `esp_lcd` component (for LCD panel support)

## Additional Resources

- **Official Documentation**: https://docs.waveshare.com/ESP32-S3-RLCD-4.2
- **GitHub Repository**: https://github.com/waveshareteam/ESP32-S3-RLCD-4.2
- **Product Page**: https://www.waveshare.com/esp32-s3-rlcd-4.2.htm
- **Schematic**: [Download PDF](https://files.waveshare.com/wiki/ESP32-S3-RLCD-4.2/ESP32-S3-RLCD-4.2-schematic.pdf)

## Examples

For complete examples including:
- LCD drawing with LVGL
- RTC time management (PCF85063)
- Temperature/humidity monitoring (SHTC3)
- Audio recording and playback
- Factory test program

Visit the official GitHub repository:  
https://github.com/waveshareteam/ESP32-S3-RLCD-4.2/tree/main/Example

## Notes

1. **LCD Type**: The RLCD (Reflective LCD) display is designed for sunlight readability without a backlight. It uses reflective technology similar to e-paper displays but with faster refresh rates.

2. **Power Management**: The board includes an 18650 battery holder and charge management. Battery monitoring requires ADC configuration (not included in this BSP).

3. **Audio**: Audio codec initialization (ES7210/ES8311) is not included in this base BSP. Refer to Waveshare's official examples for audio implementation.

4. **Portrait vs Landscape**: The default configuration is 300×400 (portrait). For landscape mode, swap width/height in Kconfig.

## License

This component is provided as-is for use with Waveshare ESP32-S3-RLCD-4.2 hardware.

## Author

Created based on Waveshare official documentation and examples.

---

**Board Vendor**: Waveshare  
**Board Version**: 1.0  
**Component Version**: 1.0.0
