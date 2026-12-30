/**
 * @file c8/graphics.c
 *
 * Backend-agnostic graphics-related functions
 */

#include "graphics.h"

/**
 * @brief Get the value of (x,y) from `display`
 *
 * @param display `C8_Display` to get pixel from
 * @param x the x value
 * @param y the y value
 *
 * @return pointer to value of (x,y) in `display`
 */
uint8_t* c8_get_pixel(C8_Display* display, int x, int y) {
    int width
        = (display->mode == C8_DISPLAYMODE_LOW) ? C8_LOW_DISPLAY_WIDTH : C8_HIGH_DISPLAY_WIDTH;
    x %= width;
    return &display->p[y * width + x];
}
