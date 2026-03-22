# TEST_ST7305_LVGL — LVGL v9 + esp_lv_adapter (TEST_MODE 4)

Tests LVGL v9 rendering on the ST7305 monochrome reflective LCD using the `esp_lv_adapter` component.

## Overview

| Parameter       | Value                             |
|-----------------|-----------------------------------|
| TEST_MODE       | 4                                 |
| Source          | `main/test_st7305_lvgl.c`         |
| Duration        | 5 seconds then returns            |
| Display         | 400x300 landscape, monochrome panel |
| LVGL version    | v9.5.0                            |
| Adapter         | espressif/esp_lvgl_adapter ^0.4.1 |

## How to Run

In `main/main.c`, set:

```c
#define TEST_MODE 4
```

Then build and flash:

```bash
ninja -C build && idf.py flash monitor
```

## Architecture

```
LVGL timer task
     │
     ▼
st7305_flush_cb()          ← overrides adapter default flush
     │
     ├── esp_lcd_panel_draw_bitmap()   ← convert 1bpp → ST7305 hw format
     └── esp_lcd_st7305_refresh()      ← SPI RAMWR push to display
```

The `esp_lv_adapter` is registered with:
- Interface: `ESP_LV_ADAPTER_PANEL_IF_OTHER` (SPI)
- Rotation: `ESP_LV_ADAPTER_ROTATE_0`
- Profile is selected by build config:
     - `LV_COLOR_DEPTH=1`: `SPI_MONO_DEFAULT_CONFIG` + `HTILED`
     - `LV_COLOR_DEPTH=16`: `SPI_WITHOUT_PSRAM_DEFAULT_CONFIG` (RGB565 path)

The custom flush callback converts LVGL flush areas into a packed 1bpp framebuffer and then pushes to ST7305 using the selected backend (`panel` or `gfx`).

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

Optional native I1 profile:

```kconfig
CONFIG_LV_COLOR_DEPTH_1=y
CONFIG_LV_COLOR_DEPTH=1
```

Both profiles are supported by `main/test_st7305_lvgl.c`.

## Expected Output

Serial monitor:
```
I (xxx) st7305: Lookup tables initialized successfully
I (xxx) esp_lvgl:adapter: LVGL adapter initialized successfully
I (xxx) ST7305_LVGL: LVGL test completed
```

Display: White background with "LVGL v9 + ST7305" text centered.

## Notes

### FPS/CPU Performance Monitor (SYSMON)

The LVGL built-in sysmon performance monitor (`CONFIG_LV_USE_SYSMON=y`, `CONFIG_LV_USE_PERF_MONITOR=y`) works correctly with this test. FPS and CPU% are displayed in the top-left corner of the screen.

Both `LV_COLOR_DEPTH=1` and `LV_COLOR_DEPTH=16` profiles are supported.

## Relevant Files

| File | Purpose |
|------|---------|
| `main/test_st7305_lvgl.c` | Test implementation |
| `main/test_st7305_lvgl.h` | Public header |
| `main/idf_component.yml` | LVGL + adapter dependency declarations |
| `sdkconfig.defaults` | `LV_COLOR_DEPTH=1` and LVGL Kconfig overrides |
| `components/esp_lcd_st7305/esp_lcd_st7305.c` | ST7305 driver (draw_bitmap + refresh) |
| `components/esp32_s3_rlcd_4in2/` | BSP — provides `bsp_lcd_init()`, `io_handle`, `panel_handle` |
