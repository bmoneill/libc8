#include "c8/graphics.h"
#include "c8/private/exception.h"

#include "unity.h"

#include <SDL.h>
#include <SDL_mixer.h>
#include <string.h>

extern SDL_Renderer* c8_renderer;
extern SDL_Window*   c8_window;
extern Mix_Chunk*    c8_wave_chunk;

C8_Display           display;
int                  colors[2] = { 0x112233, 0xFF8040 };
int                  key[18];

// None of these tests need a display or an audio device
void setUp(void) {
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    memset(&display, 0, sizeof(display));
    memset(key, 0, sizeof(key));
    memset(c8_exception, 0, sizeof(c8_exception));
    TEST_ASSERT_EQUAL_INT(0, c8_init_graphics());
}

void       tearDown(void) { c8_deinit_graphics(); }

static int get_color(int x, int y) {
    uint32_t color = 0;
    SDL_Rect rect  = { x, y, 1, 1 };
    SDL_RenderReadPixels(c8_renderer, &rect, SDL_PIXELFORMAT_ARGB8888, &color, sizeof(color));
    return color & 0xFFFFFF;
}

static void push_key(uint32_t type, SDL_Keycode sym) {
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type           = type;
    e.key.keysym.sym = sym;
    SDL_PushEvent(&e);
}

void test_c8_init_graphics_WithNoAudioDevice(void) {
    c8_deinit_graphics();
    SDL_setenv("SDL_AUDIODRIVER", "invalid", 1);
    TEST_ASSERT_EQUAL_INT(0, c8_init_graphics());
    TEST_ASSERT_NULL(c8_wave_chunk);
    TEST_ASSERT_EQUAL_INT(0, c8_render(&display, colors));
    TEST_ASSERT_EQUAL_INT(0, c8_sound_play());
    TEST_ASSERT_EQUAL_INT(0, c8_sound_stop());
}

void test_c8_init_graphics_WithNoVideoDevice(void) {
    c8_deinit_graphics();
    SDL_setenv("SDL_VIDEODRIVER", "invalid", 1);
    TEST_ASSERT_EQUAL_INT(C8_GRAPHICS_EXCEPTION, c8_init_graphics());
    TEST_ASSERT_NULL(c8_window);
    TEST_ASSERT_NULL(c8_renderer);
}

void test_c8_deinit_graphics_WhereAlreadyDeinitialized(void) {
    TEST_ASSERT_EQUAL_INT(0, c8_sound_play());
    TEST_ASSERT_EQUAL_INT(0, c8_deinit_graphics());
    TEST_ASSERT_EQUAL_INT(0, c8_deinit_graphics());
    TEST_ASSERT_EQUAL_INT(0, c8_sound_play());
    TEST_ASSERT_EQUAL_INT(0, c8_sound_stop());
}

void test_c8_render_WithLowDisplayMode(void) {
    display.mode                    = C8_DISPLAYMODE_LOW;
    *c8_get_pixel(&display, 0, 0)   = 1;
    *c8_get_pixel(&display, 63, 31) = 1;
    TEST_ASSERT_EQUAL_INT(0, c8_render(&display, colors));

    // Each pixel is 12x12
    TEST_ASSERT_EQUAL_HEX32(colors[1], get_color(0, 0));
    TEST_ASSERT_EQUAL_HEX32(colors[1], get_color(11, 11));
    TEST_ASSERT_EQUAL_HEX32(colors[0], get_color(12, 0));
    TEST_ASSERT_EQUAL_HEX32(colors[0], get_color(0, 12));
    TEST_ASSERT_EQUAL_HEX32(colors[1], get_color(63 * 12, 31 * 12));
}

void test_c8_render_WithHighDisplayMode(void) {
    display.mode                     = C8_DISPLAYMODE_HIGH;
    *c8_get_pixel(&display, 0, 0)    = 1;
    *c8_get_pixel(&display, 127, 63) = 1;
    TEST_ASSERT_EQUAL_INT(0, c8_render(&display, colors));

    // Each pixel is 6x6
    TEST_ASSERT_EQUAL_HEX32(colors[1], get_color(0, 0));
    TEST_ASSERT_EQUAL_HEX32(colors[1], get_color(5, 5));
    TEST_ASSERT_EQUAL_HEX32(colors[0], get_color(6, 0));
    TEST_ASSERT_EQUAL_HEX32(colors[0], get_color(0, 6));
    TEST_ASSERT_EQUAL_HEX32(colors[1], get_color(127 * 6, 63 * 6));
}

void test_c8_sound_play_WhereAlreadyPlaying(void) {
    TEST_ASSERT_EQUAL_INT(0, c8_sound_play());
    TEST_ASSERT_EQUAL_INT(0, c8_sound_play());
    TEST_ASSERT_EQUAL_INT(1, Mix_Playing(-1));

    TEST_ASSERT_EQUAL_INT(0, c8_sound_stop());
    TEST_ASSERT_EQUAL_INT(0, Mix_Playing(-1));

    TEST_ASSERT_EQUAL_INT(0, c8_sound_play());
    TEST_ASSERT_EQUAL_INT(1, Mix_Playing(-1));
}

void test_c8_sound_play_WhereReinitialized(void) {
    TEST_ASSERT_EQUAL_INT(0, c8_sound_play());
    c8_deinit_graphics();
    TEST_ASSERT_EQUAL_INT(0, c8_init_graphics());
    TEST_ASSERT_EQUAL_INT(0, Mix_Playing(-1));
    TEST_ASSERT_EQUAL_INT(0, c8_sound_play());
    TEST_ASSERT_EQUAL_INT(1, Mix_Playing(-1));
}

void test_c8_sound_stop_WhereNotPlaying(void) {
    TEST_ASSERT_EQUAL_INT(0, c8_sound_stop());
    TEST_ASSERT_EQUAL_INT(0, Mix_Playing(-1));
}

void test_c8_tick_WithKeyPress(void) {
    push_key(SDL_KEYDOWN, SDLK_q);
    TEST_ASSERT_EQUAL_INT(-1, c8_tick(key));
    TEST_ASSERT_EQUAL_INT(1, key[4]);

    push_key(SDL_KEYUP, SDLK_q);
    TEST_ASSERT_EQUAL_INT(4, c8_tick(key));
    TEST_ASSERT_EQUAL_INT(0, key[4]);
}

void test_c8_tick_WhereOtherKeysReleasedAfter(void) {
    push_key(SDL_KEYUP, SDLK_q);
    push_key(SDL_KEYUP, SDLK_SPACE);
    TEST_ASSERT_EQUAL_INT(4, c8_tick(key));

    push_key(SDL_KEYUP, SDLK_q);
    push_key(SDL_KEYUP, SDLK_p);
    TEST_ASSERT_EQUAL_INT(4, c8_tick(key));

    push_key(SDL_KEYUP, SDLK_q);
    push_key(SDL_KEYUP, SDLK_w);
    TEST_ASSERT_EQUAL_INT(4, c8_tick(key));
}

void test_c8_tick_WhereDebugKeyReleased(void) {
    key[16] = 1;
    push_key(SDL_KEYUP, SDLK_p);
    TEST_ASSERT_EQUAL_INT(-1, c8_tick(key));
    TEST_ASSERT_EQUAL_INT(0, key[16]);
}

void test_c8_tick_WhereQuitting(void) {
    SDL_Event e;
    memset(&e, 0, sizeof(e));
    e.type = SDL_QUIT;
    SDL_PushEvent(&e);
    TEST_ASSERT_EQUAL_INT(-2, c8_tick(key));
}
