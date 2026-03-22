# TEST_ST7305_PANEL — ST7305 Panel API Test (TEST_MODE 0)

## Purpose

`TEST_MODE 0` runs the direct panel API test in `main/test_st7305.c`.

This validates the core ST7305 panel path:
- SPI bus + panel IO setup
- `esp_lcd_panel` lifecycle (`reset`, `init`, `disp_on_off`)
- 1bpp framebuffer rendering via `esp_lcd_panel_draw_bitmap()`
- panel flush via `esp_lcd_st7305_refresh()`

## Current Test Sequence

At startup the test performs one explicit configuration pass:
1. Initialize panel (`esp_lcd_new_panel_st7305`)
2. Reset panel
3. Apply transforms (`mirror=false`, `swap_xy=false`)
4. Call `esp_lcd_panel_init()`
5. Set inversion OFF (`esp_lcd_panel_invert_color(panel, false)`)
6. Display ON
7. Run pattern suite (`test_draw_bitmap`)

After that, the test enters a continuous loop and repeatedly redraws patterns on the same panel handle.

## How To Run

Set mode in `main/main.c`:

```c
#define TEST_MODE 0
```

Build/flash/monitor:

```bash
idf.py build flash monitor
```

## Pattern Coverage

`test_draw_bitmap()` currently includes:
- full white, full black
- vertical and horizontal stripes
- checkerboard
- diagonal stripes
- border frame
- grid lines
- concentric rectangles
- center cross
- dithered gradient
- corner triangles
- random pattern

## Expected Behavior

- Console shows `ST7305_TEST` logs and successful init.
- Display cycles through patterns repeatedly.
- With inversion OFF in this test:
  - bit `1` is visible black
  - bit `0` is visible white

## Recommended sdkconfig (for consistent behavior)

These panel tests are independent from LVGL color depth, but this project is stable with:

```kconfig
CONFIG_ESP_TASK_WDT_EN=y
CONFIG_ESP_TASK_WDT_TIMEOUT_S=5
CONFIG_FREERTOS_HZ=100
```

If running LVGL modes in the same firmware profile, keep the LVGL recommended block documented in:
- `docs/TEST_ST7305_LVGL.md`
- `docs/TEST_ST7305_LVGL_PORT.md`

## Related Files

- `main/main.c`
- `main/test_st7305.c`
- `components/esp_lcd_st7305/esp_lcd_st7305.c`
- `components/esp_lcd_st7305/include/esp_lcd_st7305.h`
