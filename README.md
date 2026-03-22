# ST7305 Panel Tests

This project includes panel and LVGL-oriented test modes:

- `test_panel` (implemented in `main/test_st7305.c`): basic and pattern tests using `esp_lcd_panel_draw_bitmap()` + `esp_lcd_st7305_refresh()`.
- `test_avi_panel` (implemented in `main/test_st7305_avi_panel.c`): AVI MJPEG playback path using `esp_lcd_panel` directly.
- `test_lvgl_adapter` (implemented in `main/test_st7305_lvgl.c`): LVGL v9 via `esp_lvgl_adapter`.
- `test_lvgl_port` (implemented in `main/test_st7305_lvgl_port.c`): LVGL v9 via `esp_lvgl_port`.

Detailed guides:

- `docs/TEST_ST7305_PANEL.md`
- `docs/TEST_ST7305_AVI_PANEL.md`
- `docs/TEST_ST7305_LVGL.md`
- `docs/TEST_ST7305_LVGL_PORT.md`

## Test Mode Map

- `TEST_MODE 0`: panel pattern test (`test_panel`)
- `TEST_MODE 3`: AVI playback over panel path (`test_avi_panel`)
- `TEST_MODE 4`: LVGL v9 via `esp_lvgl_adapter`
- `TEST_MODE 5`: LVGL v9 via `esp_lvgl_port`

## Select Test Mode

Edit `main/main.c`:

```c
#define TEST_MODE 0   // test_panel
// or
#define TEST_MODE 3   // test_avi_panel
// or
#define TEST_MODE 4   // LVGL adapter
// or
#define TEST_MODE 5   // LVGL port
```

## Build and Flash

```bash
idf.py build flash monitor
```

## Notes

- Display format is monochrome 1bpp.
- For current panel config with inversion OFF: bit `1` appears black, bit `0` appears white.
- `test_avi_panel` expects AVI file path: `/sdcard/video/Hello.avi`.

## Relevant Files

- `main/main.c`
- `main/test_st7305.c`
- `main/test_st7305_avi_panel.c`
- `main/test_st7305_avi_panel.h`
- `main/test_st7305_lvgl.c`
- `main/test_st7305_lvgl_port.c`
