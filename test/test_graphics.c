#include "c8/chip8.h"
#include "c8/graphics.h"
#include "c8/private/exception.h"

#include "unity.h"

#include <string.h>

C8   c8;

void setUp(void) { memset(&c8, 0, sizeof(C8)); }
void tearDown(void) {}

void test_c8_get_pixel_withLowDisplayMode(void) {
    c8.display.mode = C8_DISPLAYMODE_LOW;
    c8.display.p[0] = 1;
    TEST_ASSERT_EQUAL_INT(1, *c8_get_pixel(&c8.display, 0, 0));
}

void test_c8_get_pixel_withHighDisplayMode(void) {
    c8.display.mode = C8_DISPLAYMODE_HIGH;
    c8.display.p[0] = 1;
    TEST_ASSERT_EQUAL_INT(1, *c8_get_pixel(&c8.display, 0, 0));
}

void test_c8_rgb_macros(void) {
    TEST_ASSERT_EQUAL_HEX8(0xAB, C8_RGB_R(0xABCDEF));
    TEST_ASSERT_EQUAL_HEX8(0xCD, C8_RGB_G(0xABCDEF));
    TEST_ASSERT_EQUAL_HEX8(0xEF, C8_RGB_B(0xABCDEF));
}

void test_c8_rgb_macros_WithExpression(void) {
    TEST_ASSERT_EQUAL_HEX8(0xFF, C8_RGB_R(0xFF0000 | 0x00FF00));
    TEST_ASSERT_EQUAL_HEX8(0xFF, C8_RGB_G(0xFF0000 | 0x00FF00));
    TEST_ASSERT_EQUAL_HEX8(0x00, C8_RGB_B(0xFF0000 | 0x00FF00));
}

void test_c8_graphics_WithNoGraphics(void) {
#ifdef NO_GRAPHICS
    int key[18] = { 0 };
    TEST_ASSERT_EQUAL_INT(C8_GRAPHICS_EXCEPTION, c8_init_graphics());
    TEST_ASSERT_EQUAL_INT(C8_GRAPHICS_EXCEPTION, c8_render(&c8.display, c8.colors));
    TEST_ASSERT_EQUAL_INT(C8_GRAPHICS_EXCEPTION, c8_tick(key));
    TEST_ASSERT_EQUAL_INT(C8_GRAPHICS_EXCEPTION, c8_sound_play());
    TEST_ASSERT_EQUAL_INT(C8_GRAPHICS_EXCEPTION, c8_sound_stop());
    TEST_ASSERT_EQUAL_INT(0, c8_deinit_graphics());
#else
    TEST_IGNORE_MESSAGE("Only applies when SDL2 and NCURSES are off");
#endif
}
