# ST7305 AVI Playback Test

Plays an MJPEG AVI file from a TF (SD) card on the Waveshare ESP32-S3-RLCD-4.2
reflective display using the ST7305 direct-SPI graphics driver.

## How it works

1. Mount the TF card over 1-bit SDMMC (probing speed, pull-ups on CMD/D0).
2. Read the entire AVI file into PSRAM.
3. Unmount the TF card — the display and SD card do not share resources.
4. Initialise the ST7305 LCD over SPI2.
5. Each MJPEG frame is decoded with the ROM TinyJPEG decoder (`rom/tjpgd.h`).
6. Decoded RGB888 pixels are converted to 8-bit grayscale, then thresholded:
   `gray >= 128` → white (1), else black (0).
7. The 1-bpp result is written to the ST7305 framebuffer and flushed to the panel.

## AVI file requirements

| Property | Value |
|----------|-------|
| Container | AVI (RIFF) |
| Video codec | MJPEG |
| Frame size | 128 × 128 pixels |
| Audio | Any (ignored) or none |

Place the file on the TF card and update `TEST_AVI_PATH` in `main.c`:

```c
#define TEST_AVI_PATH "/sdcard/video/Hello.avi"
```

## Converting video to AVI/MJPEG

Use `ffmpeg` to prepare any source video into the required format.

**Basic conversion (keep aspect ratio, pad to 128×128):**

```bash
ffmpeg -i input.mp4 \
  -vf "scale=128:128:force_original_aspect_ratio=decrease,pad=128:128:(ow-iw)/2:(oh-ih)/2" \
  -c:v mjpeg -q:v 5 \
  -an \
  Hello.avi
```

**Limit frame rate (e.g., 15 fps) to reduce file size:**

```bash
ffmpeg -i input.mp4 \
  -vf "fps=15,scale=128:128:force_original_aspect_ratio=decrease,pad=128:128:(ow-iw)/2:(oh-ih)/2" \
  -c:v mjpeg -q:v 5 \
  -an \
  Hello.avi
```

**Stretch to fill 128×128 exactly (no padding):**

```bash
ffmpeg -i input.mp4 \
  -vf "scale=128:128" \
  -c:v mjpeg -q:v 5 \
  -an \
  Hello.avi
```

| Option | Meaning |
|--------|---------|
| `-c:v mjpeg` | MJPEG video codec (required by the player) |
| `-q:v 5` | JPEG quality (2 = best, 31 = worst; 5–8 is practical for a 1bpp display) |
| `-an` | Strip audio track |

Copy the output file to the TF card at the path defined by `TEST_AVI_PATH`.

## Render mode

Two render modes are available in `test_st7305_avi.c`:

```c
/* 1 = centered 128x128 window on the 400x300 panel (default)
   0 = scale video to fill the full panel                       */
#define AVI_RENDER_WINDOWED      1

/* 1 = draw a white border around the window (windowed mode only)
   0 = no border                                                  */
#define AVI_WINDOW_BORDER_ENABLE 1
```

## Wiring

### TF Card (SDMMC 1-bit)

| Signal | GPIO |
|--------|------|
| CLK | 38 |
| CMD | 21 |
| D0 | 39 |

### ST7305 LCD (SPI2)

| Signal | GPIO |
|--------|------|
| SCK | 11 |
| MOSI | 12 |
| CS | 40 |
| DC | 5 |
| RST | 41 |

## Dependencies

- `espressif/avi_player ^2.0.0` (declared in `main/idf_component.yml`)
- `esp_lcd_st7305_gfx` local component
- ROM TinyJPEG decoder — no extra component needed on ESP32-S3
