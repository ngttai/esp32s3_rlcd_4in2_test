# TEST_ST7305_AVI_PANEL

## Purpose

`TEST_MODE 3` runs AVI MJPEG playback using the panel path from `main/test_st7305_avi_panel.c`.

This mode validates:
- AVI loading from SD card
- MJPEG decode to grayscale
- Grayscale to 1bpp conversion
- Frame update through `esp_lcd_panel_draw_bitmap()` + `esp_lcd_st7305_refresh()`
- Watchdog-safe yielding in heavy decode flow

## How To Run

1. Open `main/main.c`.
2. Set:

```c
#define TEST_MODE 3
```

3. Confirm test video path in `main/main.c`:

```c
#define TEST_AVI_PATH "/sdcard/video/Hello.avi"
```

4. Build, flash, and monitor:

```bash
idf.py build flash monitor
```

## Input Requirements

- SD card mounted and readable
- AVI file exists at `/sdcard/video/Hello.avi`
- AVI stream should be MJPEG-compatible with the player pipeline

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

Copy the output file to the TF card at the path configured in `main/main.c`:

```c
#define TEST_AVI_PATH "/sdcard/video/Hello.avi"
```

## Expected Behavior

- Logs start with `ST7305 AVI Panel Playback Test`.
- AVI loads into memory, then frames render on LCD.
- Playback ends with `Playback finished` and returns to idle loop.

## Key Source Files

- `main/main.c`
- `main/test_st7305_avi_panel.c`
- `main/test_st7305_avi_panel.h`
- `managed_components/espressif__avi_player/avi_player.c`
