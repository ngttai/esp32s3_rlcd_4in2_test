/**
 * @file test_st7305_gfx.h
 * @brief ST7305 Graphics Functions Test Header
 */

#ifndef TEST_ST7305_GFX_H
#define TEST_ST7305_GFX_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Run all graphics drawing tests
 * 
 * Tests all graphics functions:
 * - Clear and fill operations
 * - Pixel drawing
 * - Lines (horizontal, vertical, diagonal with Bresenham algorithm)
 * - Rectangles (outline and filled)
 * - Circles (outline and filled)
 * - Fill patterns (black, white, checkerboard, stripes)
 * - Bitmap drawing
 * 
 */
void test_st7305_gfx_run_all(void);

#ifdef __cplusplus
}
#endif

#endif /* TEST_ST7305_GFX_H */
