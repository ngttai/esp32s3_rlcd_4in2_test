# TEST_ST7305_LVGL_PORT — LVGL v9 + esp_lvgl_port (TEST_MODE 5)

This test runs LVGL v9 on ST7305 using `esp_lvgl_port` with `esp_lcd_panel`.

## Overview

| Parameter | Value |
|---|---|
| TEST_MODE | 5 |
| Source | `main/test_st7305_lvgl_port.c` |
| Display | ST7305, 400x300, monochrome panel |
| LVGL | `lvgl/lvgl ^9.5.0` |
| Port | `espressif/esp_lvgl_port ^2.7.2` |

## Dependencies

If `idf.py` is available in your shell:

```bash
idf.py add-dependency "lvgl/lvgl^9.5.0"
idf.py add-dependency "espressif/esp_lvgl_port^2.7.2"
```

Equivalent manifest entries in `main/idf_component.yml`:

```yaml
lvgl/lvgl:
  version: "^9.5.0"

espressif/esp_lvgl_port:
  version: "^2.7.2"
```

## Recommended sdkconfig

Recommended baseline (stable, currently used in this project):

```kconfig
CONFIG_LV_COLOR_DEPTH_16=y
CONFIG_LV_COLOR_DEPTH=16
CONFIG_LV_DRAW_SW_SUPPORT_I1=y
CONFIG_LV_DRAW_BUF_STRIDE_ALIGN=1
CONFIG_LV_DRAW_BUF_ALIGN=4
CONFIG_LV_DEF_REFR_PERIOD=33
```

Optional native I1 path:

```kconfig
CONFIG_LV_COLOR_DEPTH_1=y
CONFIG_LV_COLOR_DEPTH=1
```

## How To Run

Set test mode in `main/main.c`:

```c
#define TEST_MODE 5
```

Build/flash/monitor:

```bash
idf.py build flash monitor
```

## Flow

```
lvgl_port_init()
  -> lvgl_port_add_disp() (RGB565 or I1)
  -> custom flush callback
       -> area conversion to packed 1bpp framebuffer
       -> backend push (panel or gfx)
```

The custom flush callback supports both LVGL formats:
- `LV_COLOR_FORMAT_I1`: skips the 8-byte I1 palette prefix
- `LV_COLOR_FORMAT_RGB565`: threshold-converts to black/white

Then it pushes through selected backend.

## Backend Defines

In `main/test_st7305_lvgl_port.c`:

```c
#define ST7305_LVGL_PORT_FLUSH_BACKEND LVGL_FLUSH_BACKEND_PANEL  // or LVGL_FLUSH_BACKEND_GFX
#define ST7305_LVGL_PORT_COLOR_FORMAT   LV_COLOR_FORMAT_RGB565    // or LV_COLOR_FORMAT_I1
```

## Expected Result

- White background
- Center text: `LVGL v9 + esp_lvgl_port`
- Test runs for ~5 seconds and returns `ESP_OK`

## Known Notes

- `io_handle` must be valid for panel interface `OTHER` (SPI path).
- If performance monitor is enabled, text can look noisy/blurred in 1bpp due to dithered semi-transparency.

Recommended for clean text when using monochrome display:

```kconfig
CONFIG_LV_USE_SYSMON=n
CONFIG_LV_USE_PERF_MONITOR=n
```

## Relevant Files

- `main/test_st7305_lvgl_port.c`
- `main/test_st7305_lvgl_port.h`
- `main/main.c`
- `main/idf_component.yml`
- `sdkconfig.defaults`
