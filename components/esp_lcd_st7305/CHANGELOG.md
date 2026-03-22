# Changelog

## [1.0.0] - 2024

### Added
- Initial implementation of ESP-IDF ST7305 RLCD driver component
- Monochrome (1-bit per pixel) display support with ESP_LCD_COLOR_SPACE_MONOCHROME
- Comprehensive default initialization sequence based on Waveshare ESP32-S3-RLCD-4.2 reference
- Support for vendor-specific custom initialization commands
- SPI bus and panel IO configuration helper macros (ST7305_PANEL_BUS_SPI_CONFIG, ST7305_PANEL_IO_SPI_CONFIG)
- BSP error checking macros for configurable error handling
- esp-bsp compatible component structure

### Features
- **Optimized RLCD Initialization**:
  - NVM Load Control (0xD6) for non-volatile memory settings
  - Booster Enable (0xD1) for voltage generation
  - Gate Voltage Control (0xC0) with VGH/VGL configuration
  - VSHP/VSHN/VSLP/VSLN voltage settings (0xC1-0xC5)
  - Display timing and source/gate scan control (0xB2-0xB4)
  - VCOM control (0x62) for proper contrast
  - Frame rate and oscillator configuration (0xB0, 0xB8)
  - 1-bit per pixel interface format (0x3A: 0x11)
  - Memory Access Control (0x36: 0x48)
  - Display window configuration (0x2A, 0x2B)
  
- **Proper Reset Timing**: Hardware reset follows Waveshare specification (High 50ms → Low 20ms → High 50ms)

- **Flexible Initialization**: Users can provide custom init commands via `st7305_vendor_config_t` or use optimized defaults

### Technical Details
- Component follows esp-bsp structure conventions (matches esp_lcd_ili9341 pattern)
- Compatible with ESP-IDF 4.4+
- Requires `esp_lcd` and `driver` components
- Support for SPI communication interface
- Panel operations: reset, init, draw_bitmap, mirror, swap_xy, invert_color, disp_on_off

### Documentation
- Comprehensive README with usage examples
- API documentation in header files
- Example code for both default and custom initialization
- Detailed initialization sequence documentation

### References
- Based on Waveshare ESP32-S3-RLCD-4.2 port_bsp implementation
- ST7305 controller datasheet: https://www.displayfuture.com/Display/datasheet/controller/ST7305.pdf
