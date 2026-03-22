# ESP LCD ST7305

[![Component Registry](https://components.espressif.com/components/espressif/esp_lcd_st7305/badge.svg)](https://components.espressif.com/components/espressif/esp_lcd_st7305)

Implementation of the ST7305 RLCD (Reflective LCD) controller for ESP-IDF `esp_lcd` component.

| LCD controller | Communication interface | Component name  | Link to datasheet |
| :------------: | :---------------------: | :------------:  | :---------------: |
| ST7305         | SPI                     | esp_lcd_st7305  | [PDF](https://www.displayfuture.com/Display/datasheet/controller/ST7305.pdf) |

## Features

- **Monochrome RLCD Support**: Optimized for 1-bit per pixel reflective LCD displays
- **Comprehensive Initialization**: Based on Waveshare ESP32-S3-RLCD-4.2 reference implementation
- **Advanced Register Control**: Includes gate voltage, booster, VCOM, and timing configurations
- **Flexible Configuration**: Support for custom initialization command sequences
- **SPI Bus Configuration Macros**: Convenient helper macros for quick setup
- **esp-bsp Compatible**: Structure follows esp-bsp component standards

## Add to project

Packages from this repository are uploaded to [Espressif's component service](https://components.espressif.com/).
You can add them to your project via `idf.py add-dependency`, e.g.

```bash
idf.py add-dependency "espressif/esp_lcd_st7305^1.0.0"
```

Alternatively, you can create `idf_component.yml`. More is in [Espressif's documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-guides/tools/idf-component-manager.html).

## Initialization Sequence

The driver provides a comprehensive default initialization sequence optimized for ST7305 RLCD displays, based on the Waveshare ESP32-S3-RLCD-4.2 reference implementation. The initialization includes:

- **NVM Load Control** (0xD6): Loads non-volatile memory settings
- **Booster Control** (0xD1): Enables voltage booster circuit
- **Gate Voltage** (0xC0): Configures VGH/VGL levels for optimal contrast
- **VSHP/VSHN Settings** (0xC1, 0xC2): Source high/low positive voltage
- **VSLP/VSLN Settings** (0xC4, 0xC5): Source low positive/negative voltage
- **Display Timing** (0xB2-0xB4): Source/Gate scan control and frame rate
- **VCOM Control** (0x62): VCOM voltage for proper contrast
- **Interface Format** (0x3A): 1-bit per pixel monochrome mode (0x11)
- **Memory Access** (0x36): MADCTL configuration (0x48)
- **Display Window** (0x2A, 0x2B): Column and page address range
- **Reset Timing**: High 50ms → Low 20ms → High 50ms (Waveshare specification)

This ensures optimal display quality with proper voltage levels, timing, and contrast for monochrome reflective LCD operation.

## Example use

```c
    ESP_LOGI(TAG, "Initialize SPI bus");
    const spi_bus_config_t bus_config = ST7305_PANEL_BUS_SPI_CONFIG(EXAMPLE_PIN_NUM_LCD_PCLK,
                                                                     EXAMPLE_PIN_NUM_LCD_MOSI,
                                                                     EXAMPLE_LCD_H_RES * 80 * sizeof(uint16_t));
    ESP_ERROR_CHECK(spi_bus_initialize(EXAMPLE_LCD_HOST, &bus_config, SPI_DMA_CH_AUTO));

    ESP_LOGI(TAG, "Install panel IO");
    esp_lcd_panel_io_handle_t io_handle = NULL;
    const esp_lcd_panel_io_spi_config_t io_config = ST7305_PANEL_IO_SPI_CONFIG(EXAMPLE_PIN_NUM_LCD_CS,
                                                                                EXAMPLE_PIN_NUM_LCD_DC,
                                                                                EXAMPLE_LCD_PIXEL_CLOCK_HZ,
                                                                                example_callback,
                                                                                &example_callback_ctx);
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)EXAMPLE_LCD_HOST, &io_config, &io_handle));

/**
 * Uncomment these lines if use custom initialization commands.
 * The array should be declared as "static const" and positioned outside the function.
 */
// static const st7305_lcd_init_cmd_t lcd_init_cmds[] = {
// // {cmd, { data }, data_size, delay_ms}
//    {0xD6, (uint8_t []){0x17, 0x02}, 2, 0},  // NVM Load Control
//    {0xD1, (uint8_t []){0x01}, 1, 0},         // Booster Enable
//    {0xC0, (uint8_t []){0x11, 0x04}, 2, 0},   // Gate Voltage
//    {0x11, NULL, 0, 200},                     // Sleep Out with 200ms delay
//    {0x29, NULL, 0, 0},                       // Display On
//     ...
// };

    ESP_LOGI(TAG, "Install ST7305 panel driver");
    esp_lcd_panel_handle_t panel_handle = NULL;
    // st7305_vendor_config_t vendor_config = {  // Uncomment these lines if use custom initialization commands
    //     .init_cmds = lcd_init_cmds,
    //     .init_cmds_size = sizeof(lcd_init_cmds) / sizeof(st7305_lcd_init_cmd_t),
    // };
    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = EXAMPLE_PIN_NUM_LCD_RST,      // Set to -1 if not use
        .color_space = ESP_LCD_COLOR_SPACE_MONOCHROME,  // Required for ST7305 RLCD
        .bits_per_pixel = 1,                            // Monochrome (1 bit per pixel)
        // .vendor_config = &vendor_config,             // Uncomment if using custom init commands
    };
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7305(io_handle, &panel_config, &panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(panel_handle));
    ESP_ERROR_CHECK(esp_lcd_panel_init(panel_handle));  // Uses optimized default init sequence
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel_handle, true));
```

## Notes

- ST7305 is a monochrome RLCD (Reflective LCD) controller that supports 1-bit per pixel displays
- The display does not support color output
- Custom initialization commands can be provided via the vendor_config parameter
