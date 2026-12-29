/**
 * @file c8/private/graphics_sdl2.c
 * @note NOT EXPORTED
 *
 * SDL2 graphics implementation. When `SDL2` is defined, overrides weak
 * graphics utility function definitions in `graphics.c`.
 */

#include "../common.h"
#include "../graphics.h"
#include "exception.h"

#ifdef APPLE
#include <SDL.h>
#include <SDL_audio.h>
#include <SDL_mixer.h>
#else
#include <SDL2/SDL.h>
#include <SDL2/SDL_audio.h>
#include <SDL2/SDL_mixer.h>
#endif
#include <stdint.h>

#define C8_AUDIO_CHANNEL     0
#define C8_AUDIO_CHUNK_SIZE  512
#define C8_AUDIO_SAMPLE_RATE 44100
#define C8_AUDIO_WAVE_FREQ   440
#define C8_AUDIO_WAVE_LENGTH (C8_AUDIO_SAMPLE_RATE / C8_AUDIO_WAVE_FREQ)

C8_STATIC SDL_Window*   c8_window;
C8_STATIC SDL_Renderer* c8_renderer;
C8_STATIC int16_t       samples[C8_AUDIO_WAVE_LENGTH];
C8_STATIC Mix_Chunk*    c8_wave_chunk = NULL;

/**
 * Map of all keys to track.
 *
 * * `c8_keyMap[x][0]` is `SDL_Keycode`
 * * `c8_keyMap[x][1]` is CHIP-8 keycode
 * * `c8_keyMap[16]` enables debug mode / step,
 * * `c8_keyMap[17]` disables debug mode
 */
C8_STATIC const int c8_keyMap[18][2] = {
    { SDLK_1, 1 },   { SDLK_2, 2 },   { SDLK_3, 3 },   { SDLK_4, 0xC }, { SDLK_q, 4 },
    { SDLK_w, 5 },   { SDLK_e, 6 },   { SDLK_r, 0xD }, { SDLK_a, 7 },   { SDLK_s, 8 },
    { SDLK_d, 9 },   { SDLK_f, 0xE }, { SDLK_z, 0xA }, { SDLK_x, 0 },   { SDLK_c, 0xB },
    { SDLK_v, 0xF }, { SDLK_p, 16 }, // Enter debug mode
    { SDLK_m, 17 }, // Leave debug mode
};

C8_STATIC int c8_get_key(SDL_Keycode k);
C8_STATIC int c8_init_audio(void);

/**
 * @brief Start playing the sound.
 *
 * The sound loops until `c8_sound_stop` is called. This does nothing if the
 * sound is already playing or if there is no audio device.
 *
 * @return 0 if successful, error code otherwise.
 */
int c8_sound_play(void) {
    if (!c8_wave_chunk || Mix_Playing(C8_AUDIO_CHANNEL)) {
        return 0;
    }

    if (Mix_PlayChannel(C8_AUDIO_CHANNEL, c8_wave_chunk, -1) == -1) {
        C8_EXCEPTION(C8_AUDIO_EXCEPTION, "%s", Mix_GetError());
        return C8_AUDIO_EXCEPTION;
    }
    return 0;
}

/**
 * @brief Stop the sound playing.
 *
 * This does nothing if the sound is not playing.
 *
 * @return 0 if successful, error code otherwise.
 */
int c8_sound_stop(void) {
    if (!c8_wave_chunk) {
        return 0;
    }
    return Mix_HaltChannel(C8_AUDIO_CHANNEL) == -1 ? C8_AUDIO_EXCEPTION : 0;
}

/**
 * @brief Deinitialize the graphics library.
 */
int c8_deinit_graphics(void) {
    if (c8_wave_chunk) {
        Mix_FreeChunk(c8_wave_chunk);
        Mix_CloseAudio();
        c8_wave_chunk = NULL;
    }
    if (c8_renderer) {
        SDL_DestroyRenderer(c8_renderer);
        c8_renderer = NULL;
    }
    if (c8_window) {
        SDL_DestroyWindow(c8_window);
        c8_window = NULL;
    }
    SDL_Quit();
    return 0;
}

/**
 * @brief Initialize the graphics library.
 *
 * If the audio cannot be initialized, an error is printed and there will be no
 * sound, but this is not considered a failure.
 *
 * @return 0 if successful, error code otherwise.
 */
int c8_init_graphics(void) {
    if (SDL_Init(SDL_INIT_VIDEO)) {
        C8_EXCEPTION(C8_GRAPHICS_EXCEPTION,
                     "Failed to initialize SDL window.\n%s\n",
                     SDL_GetError());
        return C8_GRAPHICS_EXCEPTION;
    }

    if (!(c8_window = SDL_CreateWindow("CHIP8",
                                       SDL_WINDOWPOS_UNDEFINED,
                                       SDL_WINDOWPOS_UNDEFINED,
                                       C8_DEFAULT_WINDOW_WIDTH,
                                       C8_DEFAULT_WINDOW_HEIGHT,
                                       SDL_WINDOW_RESIZABLE))) {
        C8_EXCEPTION(C8_GRAPHICS_EXCEPTION,
                     "Failed to initialize SDL window.\n%s\n",
                     SDL_GetError());
        c8_deinit_graphics();
        return C8_GRAPHICS_EXCEPTION;
    }

    if (!(c8_renderer = SDL_CreateRenderer(c8_window, -1, SDL_RENDERER_ACCELERATED))) {
        C8_EXCEPTION(C8_GRAPHICS_EXCEPTION,
                     "Failed to initialize SDL renderer.\n%s\n",
                     SDL_GetError());
        c8_deinit_graphics();
        return C8_GRAPHICS_EXCEPTION;
    }

    c8_init_audio();
    return 0;
}

/**
 * Render the given display to the SDL2 window.
 *
 * @param display `C8_Display` to render
 * @param colors colors to render
 * @return 0 on success, non-zero on failure
 */
int c8_render(C8_Display* display, int* colors) {
    int result = SDL_RenderClear(c8_renderer);
    if (result == -1) {
        C8_EXCEPTION(C8_GRAPHICS_EXCEPTION, "SDL_RenderClear failed: %s", SDL_GetError());
        return C8_GRAPHICS_EXCEPTION;
    }

    result = SDL_SetRenderDrawColor(c8_renderer,
                                    C8_RGB_R(colors[1]),
                                    C8_RGB_G(colors[1]),
                                    C8_RGB_B(colors[1]),
                                    SDL_ALPHA_OPAQUE);
    if (result == -1) {
        C8_EXCEPTION(C8_GRAPHICS_EXCEPTION, "SDL_SetRenderDrawColor failed: %s", SDL_GetError());
        return C8_GRAPHICS_EXCEPTION;
    }

    // Width and height of the graphics buffer to draw (not scaled to window)
    int display_width
        = (display->mode == C8_DISPLAYMODE_LOW) ? C8_LOW_DISPLAY_WIDTH : C8_HIGH_DISPLAY_WIDTH;
    int display_height
        = (display->mode == C8_DISPLAYMODE_LOW) ? C8_LOW_DISPLAY_HEIGHT : C8_HIGH_DISPLAY_HEIGHT;

    int window_width, window_height;
    SDL_GetWindowSize(c8_window, &window_width, &window_height);

    int      scale_x = window_width / display_width;
    int      scale_y = window_height / display_height;

    SDL_Rect pix     = { 0, 0, scale_x, scale_y };

    for (int i = 0; i < display_width; i++) {
        for (int j = 0; j < display_height; j++) {
            if (*c8_get_pixel(display, i, j)) {
                pix.x  = (i % display_width) * scale_x;
                pix.y  = (j % display_height) * scale_y;
                result = SDL_RenderFillRect(c8_renderer, &pix);
                if (result == -1) {
                    C8_EXCEPTION(C8_GRAPHICS_EXCEPTION,
                                 "SDL_SetRenderFillRect failed: %s",
                                 SDL_GetError());
                    return C8_GRAPHICS_EXCEPTION;
                }
            }
        }
    }

    result = SDL_SetRenderDrawColor(c8_renderer,
                                    C8_RGB_R(colors[0]),
                                    C8_RGB_G(colors[0]),
                                    C8_RGB_B(colors[0]),
                                    SDL_ALPHA_OPAQUE);
    if (result == -1) {
        C8_EXCEPTION(C8_GRAPHICS_EXCEPTION, "SDL_SetRenderDrawColor failed: %s", SDL_GetError());
        return C8_GRAPHICS_EXCEPTION;
    }

    SDL_RenderPresent(c8_renderer);
    return 0;
}

/**
 * @brief Process keypresses.
 *
 * If a relevant key is pressed or released (see `c8_keyMap` in this file), this
 * function will update `key` accordingly.
 *
 * @param key pointer to int arr of keys
 *
 * @return -2 if quitting, -1 if no key was released, else returns value
 * of key released.
 */
int c8_tick(int* key) {
    SDL_Event e;
    int       pressed  = -1;
    int       released = -1;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT:
            return -2;
        case SDL_KEYDOWN:
            if ((pressed = c8_get_key(e.key.keysym.sym)) != -1) {
                key[pressed] = 1;
            }
            break;
        case SDL_KEYUP:
            if ((released = c8_get_key(e.key.keysym.sym)) != -1) {
                key[released] = 0;
            }
            break;
        }
    }

    return released > 15 ? -1 : released;
}

/**
 * @brief Convert the given SDL Keycode to a CHIP-8 keycode.
 *
 * @param k the SDL_Keycode
 *
 * @return the CHIP-8 keycode, or -1 if no match is found.
 */
C8_STATIC int c8_get_key(SDL_Keycode k) {
    for (int i = 0; i < 18; i++) {
        if (c8_keyMap[i][0] == k) {
            return c8_keyMap[i][1];
        }
    }
    return -1;
}

/**
 * @brief Open the audio device and create the sound to play.
 *
 * `c8_wave_chunk` is only set if this succeeds.
 *
 * @return 0 if successful, error code otherwise.
 */
C8_STATIC int c8_init_audio(void) {
    // Do not allow any changes to the format, because `samples` is played as is
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)
        || Mix_OpenAudioDevice(C8_AUDIO_SAMPLE_RATE,
                               AUDIO_S16SYS,
                               1,
                               C8_AUDIO_CHUNK_SIZE,
                               NULL,
                               0)) {
        C8_EXCEPTION(C8_AUDIO_EXCEPTION,
                     "Failed to initialize SDL audio mixer.\n%s\n",
                     SDL_GetError());
        return C8_AUDIO_EXCEPTION;
    }

    Mix_AllocateChannels(1);

    for (int i = 0; i < C8_AUDIO_WAVE_LENGTH; i++) {
        samples[i] = i < C8_AUDIO_WAVE_LENGTH / 2 ? INT16_MAX : INT16_MIN;
    }

    if (!(c8_wave_chunk = Mix_QuickLoad_RAW((uint8_t*) samples, sizeof(samples)))) {
        C8_EXCEPTION(C8_AUDIO_EXCEPTION, "%s", Mix_GetError());
        Mix_CloseAudio();
        return C8_AUDIO_EXCEPTION;
    }
    c8_wave_chunk->volume = MIX_MAX_VOLUME / 4;
    return 0;
}
