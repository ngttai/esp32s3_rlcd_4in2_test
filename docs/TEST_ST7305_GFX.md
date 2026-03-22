# ST7305 Graphics Test

Exercises every drawing primitive in the `esp_lcd_st7305_gfx` component on the
Waveshare ESP32-S3-RLCD-4.2 reflective display.

## Usage

`main.c` normally calls the AVI test. To switch back to the graphics test,
replace the entry point:

```c
// main.c
#include "test_st7305_gfx.h"

void app_main(void)
{
    while (1) {
        test_st7305_gfx_run_all();
        vTaskDelay(pdMS_TO_TICKS(3000));
    }
}
```

## Test sequence

`test_st7305_gfx_run_all()` runs the following sub-tests in order, each with a
short display delay so results can be observed on the panel:

| # | Sub-test | What is shown |
|---|----------|---------------|
| 1 | **Clear / Fill** | Full black, then full white |
| 2 | **Pixels** | 1 000 random white pixels |
| 3 | **Lines** | Horizontal grid → vertical grid → corner-to-centre diagonals (Bresenham) |
| 4 | **Rectangles** | Three outline rectangles, then three filled rectangles |
| 5 | **Circles** | Three circle outlines, then three filled circles |
| 6 | **Patterns** | Black → white → checkerboard → vertical stripes → horizontal stripes |
| 7 | **Bitmap** | 8×8 smiley-face glyph at native size and 4× upscaled |
| 8 | **Rotation + Invert** | Reference pattern at all four 90° rotations, then invert on/off |

## Rotation reference pattern

The rotation test draws an asymmetric reference pattern so orientation is
unambiguous:
- Top-left filled corner block
- Top-right "TL" label area
- Bottom-left diagonal line
- Bottom-right circle

Rotating through 0 → 90 → 180 → 270° moves this pattern visibly around all four
corners of the panel.

## Wiring

| Signal | GPIO |
|--------|------|
| SCK | 11 |
| MOSI | 12 |
| CS | 40 |
| DC | 5 |
| RST | 41 |

Panel resolution defaults to `400 × 300`. Override at build time with
`CONFIG_LCD_ST7305_WIDTH` / `CONFIG_LCD_ST7305_HEIGHT` if needed.

## Dependencies

- `esp_lcd_st7305_gfx` local component (direct SPI backend, no `esp_lcd` panel handle)
