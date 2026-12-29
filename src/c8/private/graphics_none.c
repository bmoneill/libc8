/**
 * @file c8/private/graphics_none.c
 * @note NOT EXPORTED
 *
 * Placeholder graphics implementation. This is only compiled when both `SDL2`
 * and `NCURSES` are off.
 *
 * These functions are in their own file so that they are left out when linking
 * a program that implements them with the static library. The linker takes
 * either all of this file or none of it, so the program must implement every
 * function defined here.
 */

#include "../graphics.h"
#include "exception.h"

/**
 * @brief Start playing the sound.
 *
 * Implementations should play the sound until `c8_sound_stop` is called, and
 * do nothing if it is already playing.
 *
 * @return 0 if successful, a negative value otherwise. Always fails here.
 */
int c8_sound_play(void) {
    C8_EXCEPTION(C8_GRAPHICS_EXCEPTION, "%s not implemented.", __func__);
    return C8_GRAPHICS_EXCEPTION;
}

/**
 * @brief Stop the sound playing.
 *
 * Implementations should do nothing if the sound is not playing.
 *
 * @return 0 if successful, a negative value otherwise. Always fails here.
 */
int c8_sound_stop(void) {
    C8_EXCEPTION(C8_GRAPHICS_EXCEPTION, "%s not implemented.", __func__);
    return C8_GRAPHICS_EXCEPTION;
}

/**
 * @brief Deinitialize the graphics library.
 *
 * This is called by `c8_deinit`, even if `c8_init_graphics` was not called.
 *
 * @return 0 if successful, a negative value otherwise. There is nothing to
 * deinitialize here, so this always returns 0.
 */
int c8_deinit_graphics(void) { return 0; }

/**
 * @brief Initialize the graphics library.
 *
 * @return 0 if successful, a negative value otherwise. Always fails here.
 */
int c8_init_graphics(void) {
    C8_EXCEPTION(C8_GRAPHICS_EXCEPTION, "%s not implemented.", __func__);
    return C8_GRAPHICS_EXCEPTION;
}

/**
 * @brief Render the given display.
 *
 * `c8_simulate` stops if this returns a negative value.
 *
 * @param display `C8_Display` to render
 * @param colors 24-bit background (`colors[0]`) and foreground (`colors[1]`) colors
 *
 * @return 0 if successful, a negative value otherwise. Always fails here.
 */
int c8_render(C8_Display* display, int* colors) {
    C8_EXCEPTION(C8_GRAPHICS_EXCEPTION, "%s not implemented.", __func__);
    return C8_GRAPHICS_EXCEPTION;
}

/**
 * @brief Process keypresses.
 *
 * Implementations should set `key[k]` to 1 when key `k` is pressed and to 0
 * when it is released. `key[0]` to `key[15]` are the CHIP-8 keys, `key[16]`
 * enables debug mode, and `key[17]` disables it.
 *
 * @param key pointer to int arr of 18 keys
 *
 * @return -2 if quitting, -1 if no CHIP-8 key was released, else returns value
 * of key released (0-15). Always fails here.
 */
int c8_tick(int* key) {
    C8_EXCEPTION(C8_GRAPHICS_EXCEPTION, "%s not implemented.", __func__);
    return C8_GRAPHICS_EXCEPTION;
}
