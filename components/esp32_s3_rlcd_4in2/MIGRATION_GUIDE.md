# Migration Guide: esp32_s3_rlcd_4in2 to esp_lcd_st7305

This document describes the changes made to migrate the `esp32_s3_rlcd_4in2` BSP component from custom SPI handling to the standardized `esp_lcd_st7305` driver.

## Overview

The BSP has been updated to use the new **esp_lcd_st7305** component, which provides:
- Standardized esp_lcd API interface
- Comprehensive ST7305 RLCD initialization (based on Waveshare reference)
- Proper monochrome display support (1-bit per pixel)
- Better integration with LVGL and other graphics libraries

## What Changed

### 1. **Component Dependencies**

**Before:**
```yaml
dependencies:
  esp_lcd: "*"
```

**After:**
```yaml
dependencies:
  esp_lcd: "*"
  esp_lcd_st7305:
    path: ../esp_lcd_st7305
    version: "*"
```

### 2. **BSP LCD Handle Structure**

**Before:**
```c
typedef struct {
    spi_device_handle_t spi_handle;  // Raw SPI handle
    gpio_num_t dc_pin;
    gpio_num_t rst_pin;
    gpio_num_t te_pin;
    uint16_t width;
    uint16_t height;
} bsp_lcd_handle_t;
```

**After:**
```c
typedef struct {
    esp_lcd_panel_io_handle_t io_handle;     // esp_lcd panel IO handle
    esp_lcd_panel_handle_t panel_handle;     // esp_lcd panel handle (ST7305)
    uint16_t width;
    uint16_t height;
} bsp_lcd_handle_t;
```

### 3. **LCD Initialization**

**Before:** Custom SPI initialization with manual GPIO control
```c
// Manual GPIO setup for DC, RST
// Manual reset sequence
// Raw SPI device configuration
spi_bus_add_device(BSP_LCD_SPI_HOST, &devcfg, &lcd_handle->spi_handle);
```

**After:** esp_lcd API with ST7305 driver
```c
// Uses ST7305_PANEL_BUS_SPI_CONFIG macro
// Uses ST7305_PANEL_IO_SPI_CONFIG macro
esp_lcd_new_panel_io_spi(..., &lcd_handle->io_handle);
esp_lcd_new_panel_st7305(..., &lcd_handle->panel_handle);
esp_lcd_panel_reset(lcd_handle->panel_handle);
esp_lcd_panel_init(lcd_handle->panel_handle);
esp_lcd_panel_disp_on_off(lcd_handle->panel_handle, true);
```

### 4. **Display Control**

**Before:** Direct SPI transactions
```c
// User had to manually manage SPI transactions
// Custom command/data protocol
```

**After:** Standard esp_lcd APIs
```c
// Standard esp_lcd operations
esp_lcd_panel_draw_bitmap(panel_handle, x, y, w, h, data);
esp_lcd_panel_mirror(panel_handle, mirror_x, mirror_y);
esp_lcd_panel_swap_xy(panel_handle, swap);
esp_lcd_panel_invert_color(panel_handle, invert);
esp_lcd_panel_disp_on_off(panel_handle, on);
```

## Migration Steps for Application Code

### Step 1: Update Includes
```c
// Add these includes
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_st7305.h"
```

### Step 2: Update Handle Access

**Before:**
```c
bsp_lcd_handle_t lcd;
bsp_lcd_init(&lcd);
// Direct SPI access
spi_device_transmit(lcd.spi_handle, &trans);
```

**After:**
```c
bsp_lcd_handle_t lcd;
bsp_lcd_init(&lcd);
// Use esp_lcd APIs
esp_lcd_panel_draw_bitmap(lcd.panel_handle, 0, 0, width, height, buffer);
```

### Step 3: Update Display Operations

**Drawing to Display:**
```c
// Before: Manual SPI transactions with custom protocol

// After: Standard esp_lcd API
uint8_t *framebuffer; // 1-bit per pixel (width * height / 8 bytes)
esp_lcd_panel_draw_bitmap(lcd.panel_handle, 
                         0, 0,                    // x_start, y_start
                         BSP_LCD_WIDTH, BSP_LCD_HEIGHT,  // x_end, y_end
                         framebuffer);
```

**Display Control:**
```c
// Turn display on/off
esp_lcd_panel_disp_on_off(lcd.panel_handle, true);  // On
esp_lcd_panel_disp_on_off(lcd.panel_handle, false); // Off

// Mirror display
esp_lcd_panel_mirror(lcd.panel_handle, true, false);

// Swap X/Y for rotation
esp_lcd_panel_swap_xy(lcd.panel_handle, true);
```

## Benefits of Migration

1. **Standardization**: Uses esp-idf standard esp_lcd APIs
2. **Better Initialization**: Comprehensive ST7305 register configuration based on Waveshare reference
3. **Easier Integration**: Works seamlessly with LVGL and other graphics libraries
4. **Proper Monochrome Support**: Uses ESP_LCD_COLOR_SPACE_MONOCHROME (1-bit per pixel)
5. **Maintainability**: Separation of concerns - BSP handles board pins, driver handles LCD protocol
6. **Flexibility**: Supports custom initialization sequences if needed

## Display Specifications

- **Resolution**: 300×400 (portrait) or 400×300 (landscape)
- **Color Depth**: 1-bit per pixel (monochrome)
- **Framebuffer Size**: 300 × 400 / 8 = 15,000 bytes
- **Interface**: SPI (20MHz max)
- **Controller**: ST7305 RLCD driver

## Notes

- The ST7305 is a **monochrome RLCD** (Reflective LCD) controller
- Only supports `ESP_LCD_COLOR_SPACE_MONOCHROME` color space
- Framebuffer requires 1 bit per pixel (15KB for 300×400)
- Reset timing follows Waveshare specification (50ms-20ms-50ms)
- Default initialization uses optimized register settings from Waveshare reference

## Example: LVGL Integration

```c
#include "esp32_s3_rlcd_4in2.h"
#include "lvgl.h"

static bsp_lcd_handle_t lcd_handle;

static void lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_map)
{
    esp_lcd_panel_draw_bitmap(lcd_handle.panel_handle,
                             area->x1, area->y1,
                             area->x2 + 1, area->y2 + 1,
                             color_map);
    lv_disp_flush_ready(drv);
}

void app_main(void)
{
    // Initialize BSP
    bsp_lcd_init(&lcd_handle);
    
    // Initialize LVGL
    lv_init();
    
    // Create display driver
    static lv_disp_draw_buf_t draw_buf;
    static lv_color_t buf[BSP_LCD_WIDTH * 10];
    lv_disp_draw_buf_init(&draw_buf, buf, NULL, BSP_LCD_WIDTH * 10);
    
    static lv_disp_drv_t disp_drv;
    lv_disp_drv_init(&disp_drv);
    disp_drv.flush_cb = lvgl_flush_cb;
    disp_drv.draw_buf = &draw_buf;
    disp_drv.hor_res = BSP_LCD_WIDTH;
    disp_drv.ver_res = BSP_LCD_HEIGHT;
    lv_disp_drv_register(&disp_drv);
    
    // Use LVGL...
}
```

## Support

For issues or questions:
- ST7305 driver: See `components/esp_lcd_st7305/README.md`
- BSP issues: See `components/esp32_s3_rlcd_4in2/README.md`
- Waveshare reference: https://github.com/waveshareteam/ESP32-S3-RLCD-4.2
