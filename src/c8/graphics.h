/**
 * @file c8/graphics.h
 *
 * Function declarations for graphics display are here.
 *
 * Only `c8_get_pixel` is defined in graphics.c. The other functions are defined
 * by the graphics backend (see graphics_sdl2.c, graphics_ncurses.c, and
 * graphics_none.c). Declarations are library agnostic so a different graphics
 * backend can be used.
 */

#ifndef C8_GRAPHICS_H
#define C8_GRAPHICS_H

#include "error.h"

#include <stdint.h>

/**
 * @brief Width of the low-resolution display.
 */
#define C8_LOW_DISPLAY_WIDTH 64

/**
 * @brief Height of the low-resolution display.
 */
#define C8_LOW_DISPLAY_HEIGHT 32

/**
 * @brief Width of the high-resolution display.
 */
#define C8_HIGH_DISPLAY_WIDTH 128

/**
 * @brief Height of the high-resolution display.
 */
#define C8_HIGH_DISPLAY_HEIGHT 64

/**
 * @brief Default window width.
 */
#define C8_DEFAULT_WINDOW_WIDTH 800

/**
 * @brief Default window height.
 */
#define C8_DEFAULT_WINDOW_HEIGHT 400

/**
 * @brief Low resolution display mode.
 */
#define C8_DISPLAYMODE_LOW 0

/**
 * @brief High resolution display mode.
 */
#define C8_DISPLAYMODE_HIGH 1

/**
 * @brief Get the red value of the given 24-bit color.
 */
#define C8_RGB_R(i) (((i) >> 16) & 0xFF)

/**
 * @brief Get the green value of the given 24-bit color.
 */
#define C8_RGB_G(i) (((i) >> 8) & 0xFF)

/**
 * @brief Get the blue value of the given 24-bit color.
 */
#define C8_RGB_B(i) (((i) >> 0) & 0xFF)

/**
  * @struct C8_Display
  * @brief Represents a graphics display.
  *
  */
typedef struct {
    uint8_t p[C8_HIGH_DISPLAY_WIDTH * C8_HIGH_DISPLAY_HEIGHT]; //!< Pixels (1D array)
    uint8_t mode; //!< Display mode (`C8_DISPLAYMODE_LOW` or `C8_DISPLAYMODE_HIGH`)
} C8_Display;

#ifdef __cplusplus
extern "C" {
#endif

uint8_t*   c8_get_pixel(C8_Display*, int, int);

extern int c8_sound_play(void);
extern int c8_sound_stop(void);
extern int c8_deinit_graphics(void);
extern int c8_init_graphics(void);
extern int c8_render(C8_Display*, int*);
extern int c8_tick(int*);

#ifdef __cplusplus
}
#endif

#endif
