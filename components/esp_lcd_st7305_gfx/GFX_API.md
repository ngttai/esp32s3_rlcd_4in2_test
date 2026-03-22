# ST7305 Graphics Functions (GFX) API

## Overview

The ST7305 Graphics Functions (GFX) provide a high-level drawing API for creating graphics on the ST7305 reflective LCD display. The API is inspired by Adafruit GFX but optimized for monochrome 1-bit-per-pixel displays.

## Features

- **Framebuffer Management**: Automatic framebuffer allocation and management
- **Basic Drawing**: Pixels, lines, rectangles, circles
- **Efficient Algorithms**: Bresenham line algorithm, midpoint circle algorithm
- **Fill Patterns**: Black, white, checkerboard, and stripe patterns
- **Bitmap Support**: Draw precomputed bitmap images
- **Bounds Checking**: All drawing functions include automatic bounds validation

## Quick Start

### 1. Create Graphics Context

```c
#include "esp_lcd_st7305_gfx.h"

st7305_gfx_t gfx;
st7305_gfx_create(panel, 400, 300, &gfx);
```

### 2. Draw Graphics

```c
// Clear display
st7305_gfx_clear(&gfx);

// Draw a rectangle
st7305_gfx_draw_rect(&gfx, 10, 10, 100, 80, 1);

// Draw a filled circle
st7305_gfx_draw_filled_circle(&gfx, 200, 150, 50, 1);

// Draw a line
st7305_gfx_draw_line(&gfx, 0, 0, 400, 300, 1);
```

### 3. Update Display

```c
// Send framebuffer to display
st7305_gfx_refresh(&gfx);
```

### 4. Cleanup

```c
st7305_gfx_destroy(&gfx);
```

## API Reference

### Context Management

#### st7305_gfx_create()

Creates a graphics context with an allocated framebuffer.

```c
esp_err_t st7305_gfx_create(esp_lcd_panel_handle_t panel, 
                            uint16_t width, 
                            uint16_t height, 
                            st7305_gfx_t *gfx);
```

**Parameters:**
- `panel`: LCD panel handle (from esp_lcd)
- `width`: Display width in pixels
- `height`: Display height in pixels
- `gfx`: Pointer to graphics context structure

**Returns:** ESP_OK on success, ESP_ERR_NO_MEM if memory allocation fails

**Example:**
```c
st7305_gfx_t gfx;
ESP_ERROR_CHECK(st7305_gfx_create(panel, 400, 300, &gfx));
```

#### st7305_gfx_destroy()

Frees the framebuffer and destroys the graphics context.

```c
void st7305_gfx_destroy(st7305_gfx_t *gfx);
```

#### st7305_gfx_refresh()

Sends the framebuffer to the LCD display.

```c
esp_err_t st7305_gfx_refresh(st7305_gfx_t *gfx);
```

**Note:** This function blocks until the display update is complete.

### Fill Operations

#### st7305_gfx_clear()

Clears the framebuffer (fills with black/0).

```c
void st7305_gfx_clear(st7305_gfx_t *gfx);
```

#### st7305_gfx_fill()

Fills the framebuffer with white (1).

```c
void st7305_gfx_fill(st7305_gfx_t *gfx);
```

### Pixel Operations

#### st7305_gfx_draw_pixel()

Draws a single pixel at (x, y).

```c
void st7305_gfx_draw_pixel(st7305_gfx_t *gfx, 
                           uint16_t x, 
                           uint16_t y, 
                           uint8_t color);
```

**Parameters:**
- `color`: 0 = black (off), 1 = white (on)

**Example:**
```c
// Draw white pixel at (100, 150)
st7305_gfx_draw_pixel(&gfx, 100, 150, 1);
```

#### st7305_gfx_get_pixel()

Gets the value of a pixel at (x, y).

```c
uint8_t st7305_gfx_get_pixel(st7305_gfx_t *gfx, 
                             uint16_t x, 
                             uint16_t y);
```

**Returns:** Pixel color (0 or 1)

### Line Operations

#### st7305_gfx_draw_hline()

Draws a horizontal line.

```c
void st7305_gfx_draw_hline(st7305_gfx_t *gfx, 
                           uint16_t x_start, 
                           uint16_t y, 
                           uint16_t length, 
                           uint8_t color);
```

**Example:**
```c
// Draw white horizontal line from x=10 to x=100 at y=50
st7305_gfx_draw_hline(&gfx, 10, 50, 90, 1);
```

#### st7305_gfx_draw_vline()

Draws a vertical line.

```c
void st7305_gfx_draw_vline(st7305_gfx_t *gfx, 
                           uint16_t x, 
                           uint16_t y_start, 
                           uint16_t length, 
                           uint8_t color);
```

#### st7305_gfx_draw_line()

Draws a line between two points using Bresenham algorithm.

```c
void st7305_gfx_draw_line(st7305_gfx_t *gfx, 
                          uint16_t x0, 
                          uint16_t y0, 
                          uint16_t x1, 
                          uint16_t y1, 
                          uint8_t color);
```

**Example:**
```c
// Draw diagonal line from (0, 0) to (400, 300)
st7305_gfx_draw_line(&gfx, 0, 0, 400, 300, 1);
```

**Performance Note:** Bresenham algorithm is used for accurate diagonal lines with minimal pixel errors.

### Rectangle Operations

#### st7305_gfx_draw_rect()

Draws a rectangle outline.

```c
void st7305_gfx_draw_rect(st7305_gfx_t *gfx, 
                          uint16_t x, 
                          uint16_t y, 
                          uint16_t width, 
                          uint16_t height, 
                          uint8_t color);
```

**Parameters:**
- `x, y`: Top-left corner coordinates
- `width, height`: Rectangle dimensions

**Example:**
```c
// Draw rectangle from (10, 10) with size 100x80
st7305_gfx_draw_rect(&gfx, 10, 10, 100, 80, 1);
```

#### st7305_gfx_draw_filled_rect()

Draws a filled rectangle.

```c
void st7305_gfx_draw_filled_rect(st7305_gfx_t *gfx, 
                                 uint16_t x, 
                                 uint16_t y, 
                                 uint16_t width, 
                                 uint16_t height, 
                                 uint8_t color);
```

**Example:**
```c
// Draw filled white rectangle
st7305_gfx_draw_filled_rect(&gfx, 50, 50, 200, 150, 1);
```

### Circle Operations

#### st7305_gfx_draw_circle()

Draws a circle outline using the midpoint circle algorithm.

```c
void st7305_gfx_draw_circle(st7305_gfx_t *gfx, 
                            uint16_t x, 
                            uint16_t y, 
                            uint16_t radius, 
                            uint8_t color);
```

**Parameters:**
- `x, y`: Center coordinates
- `radius`: Circle radius in pixels

**Example:**
```c
// Draw circle at center (200, 150) with radius 50
st7305_gfx_draw_circle(&gfx, 200, 150, 50, 1);
```

#### st7305_gfx_draw_filled_circle()

Draws a filled circle.

```c
void st7305_gfx_draw_filled_circle(st7305_gfx_t *gfx, 
                                   uint16_t x, 
                                   uint16_t y, 
                                   uint16_t radius, 
                                   uint8_t color);
```

### Pattern Operations

#### st7305_gfx_fill_pattern()

Fills a region with a predefined pattern.

```c
void st7305_gfx_fill_pattern(st7305_gfx_t *gfx, 
                             uint16_t x, 
                             uint16_t y, 
                             uint16_t width, 
                             uint16_t height, 
                             uint8_t pattern);
```

**Pattern Types:**
- `0`: Black (all pixels off)
- `1`: White (all pixels on)
- `2`: Checkerboard pattern
- `3`: Vertical stripes
- `4`: Horizontal stripes

**Example:**
```c
// Fill entire display with checkerboard pattern
st7305_gfx_fill_pattern(&gfx, 0, 0, 400, 300, 2);

// Fill region with stripes
st7305_gfx_fill_pattern(&gfx, 100, 100, 200, 150, 4);
```

### Bitmap Operations

#### st7305_gfx_draw_bitmap()

Draws a bitmap image from raw monochrome data.

```c
void st7305_gfx_draw_bitmap(st7305_gfx_t *gfx, 
                            uint16_t x, 
                            uint16_t y, 
                            uint16_t bitmap_width, 
                            uint16_t bitmap_height, 
                            const uint8_t *bitmap, 
                            uint8_t color);
```

**Parameters:**
- `x, y`: Top-left corner position
- `bitmap_width, bitmap_height`: Bitmap dimensions
- `bitmap`: Bitmap data (1 byte = 8 pixels, MSB = leftmost pixel)
- `color`: If 1, draw as-is; if 0, invert colors

**Bitmap Format:**
Each byte contains 8 pixels, with MSB being the leftmost pixel. Example for 8x8 bitmap:

```c
const uint8_t bitmap_8x8[] = {
    0x3C,  // Row 0: 00111100 (4 pixels on, middle)
    0x42,  // Row 1: 01000010 (pixels at edges)
    0x89,  // Row 2: 10001001 (pixels at corners)
    0x89,  // Row 3: 10001001
    0x82,  // Row 4: 10000010
    0x44,  // Row 5: 01000100
    0x3C,  // Row 6: 00111100
    0x00,  // Row 7: 00000000
};
```

**Example:**
```c
// Draw bitmap at position (100, 100)
st7305_gfx_draw_bitmap(&gfx, 100, 100, 8, 8, bitmap_8x8, 1);
```

## Complete Example

```c
#include "esp_lcd_st7305_gfx.h"

void graphics_demo(esp_lcd_panel_handle_t panel) {
    st7305_gfx_t gfx;
    
    // Create graphics context
    ST_ERROR_CHECK(st7305_gfx_create(panel, 400, 300, &gfx));
    
    // Clear display
    st7305_gfx_clear(&gfx);
    
    // Draw some graphics
    st7305_gfx_draw_filled_rect(&gfx, 50, 50, 100, 80, 1);
    st7305_gfx_draw_filled_circle(&gfx, 200, 150, 40, 1);
    st7305_gfx_draw_line(&gfx, 300, 50, 350, 250, 1);
    
    // Update display
    st7305_gfx_refresh(&gfx);
    
    // Keep displayed for 5 seconds
    vTaskDelay(pdMS_TO_TICKS(5000));
    
    // Cleanup
    st7305_gfx_destroy(&gfx);
}
```

## Performance Considerations

### Memory Usage

- **Framebuffer**: (width × height) / 8 bytes
  - 400×300 display: 15,000 bytes
  - 300×400 display: 15,000 bytes

### Rendering Performance

- All drawing functions operate on the framebuffer in RAM
- `st7305_gfx_refresh()` sends the complete framebuffer to the display
- For best performance, buffer multiple drawing commands and call `refresh()` once

### Optimization Tips

1. **Batch Drawing**: Buffer multiple graphics operations before calling `refresh()`
   ```c
   st7305_gfx_draw_rect(&gfx, 10, 10, 100, 80, 1);
   st7305_gfx_draw_circle(&gfx, 200, 150, 50, 1);
   st7305_gfx_refresh(&gfx);  // Single refresh for both
   ```

2. **Update Only Changed Regions**: For future enhancement, consider partial updates
   
3. **Use Patterns for Large Areas**: `fill_pattern()` is faster than drawing individual pixels

## Troubleshooting

### Display Not Updating

Ensure `st7305_gfx_refresh()` is called after drawing:
```c
st7305_gfx_draw_pixel(&gfx, 100, 100, 1);
st7305_gfx_refresh(&gfx);  // Required!
```

### Out of Memory

If `st7305_gfx_create()` fails with ESP_ERR_NO_MEM:
- Reduce other memory allocations
- Enable SPIRAM if available
- Check for memory leaks in other parts of the application

### Drawing Outside Bounds

All functions automatically clip to display bounds. Out-of-bounds pixels are safely ignored.

## Related Documentation

- [ESP LCD Panel Interface](../../../esp-idf/docs/api-reference/peripherals/lcd.rst)
- [ST7305 Reflective LCD Controller Datasheet]
- [Bresenham Line Algorithm](https://en.wikipedia.org/wiki/Bresenham%27s_line_algorithm)
- [Midpoint Circle Algorithm](https://en.wikipedia.org/wiki/Midpoint_circle_algorithm)
