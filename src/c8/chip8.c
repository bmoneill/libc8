/**
 * @file c8/chip8.c
 *
 * Stuff for simulating and modifying `C8`s.
 */

#include "chip8.h"

#include "common.h"
#include "font.h"

#include "private/debug.h"
#include "private/exception.h"
#include "private/instruction.h"
#include "private/util.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#endif

#define C8_DEBUG(c) (c->flags & C8_FLAG_DEBUG)

/**
 * @brief Mask of all quirk flags
 */
#define C8_QUIRKS                                                                                  \
    (C8_FLAG_QUIRK_VF_RESET | C8_FLAG_QUIRK_MEMORY | C8_FLAG_QUIRK_CLIPPING                        \
     | C8_FLAG_QUIRK_SHIFTING | C8_FLAG_QUIRK_JUMPING | C8_FLAG_QUIRK_VBLANK)

/**
 * @brief Seconds between frames
 */
#define C8_FRAME_PERIOD (1.0 / 60.0)

/**
 * @brief Maximum number of seconds that `c8_simulate` may be behind and still catch up
 */
#define C8_MAX_LAG 0.1

C8_STATIC double c8_get_time(void);
C8_STATIC double c8_next_deadline(double, double, double);
C8_STATIC int    c8_parse_color(const char*, size_t);
C8_STATIC void   c8_sleep(double);

/**
 * @brief Deinitialize graphics and free c8
 *
 * @param c8 `C8` to deinitialize
 */
void c8_deinit(C8* c8) {
    c8_deinit_graphics();
    free(c8);
}

/**
 * @brief Initialize and return a `C8` with the given flags
 *
 * This function allocates memory for a new `C8` with all values set to 0
 * or their default values, adds the font to memory, and returns a pointer
 * to the `C8`.
 *
 * @param path path to ROM file
 * @param flags flags
 *
 * @return pointer to initialized `C8`, or NULL on failure.
 */
C8* c8_init(const char* path, int flags) {
    C8* c8 = (C8*) calloc(1, sizeof(C8));
    if (!c8) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION, "Could not allocate memory for C8.");
        return NULL;
    }

    c8->flags        = flags;
    c8->tickSpeed    = C8_TICK_SPEED;
    c8->colors[1]    = 0xFFFFFF;
    c8->display.mode = C8_DISPLAYMODE_LOW;
    c8->mode         = C8_MODE_CHIP8;

    if (path != NULL && c8_load_rom(c8, path) != 0) {
        free(c8);
        return NULL;
    }

    c8_set_fonts(c8, 0, 0);

    return c8;
}

/**
 * @brief Load palette from the given string into `colors`.
 *
 * The string must contain two comma-separated 24-bit hex codes, optionally
 * prefixed by `0x`, `x`, or `$`. `colors` is not changed on failure.
 *
 * @param c8 where to store the color codes
 * @param s string to load
 *
 * @return 0 if success, C8_INVALID_PARAMETER_EXCEPTION if failure
 */
int c8_load_palette_s(C8* c8, char* s) {
    int         bg    = -1;
    int         fg    = -1;
    const char* comma = strchr(s, ',');

    if (comma) {
        bg = c8_parse_color(s, comma - s);
        fg = c8_parse_color(comma + 1, strlen(comma + 1));
    }

    if (bg == -1 || fg == -1) {
        C8_EXCEPTION(C8_INVALID_PARAMETER_EXCEPTION, "Invalid color palette: %s", s);
        return C8_INVALID_PARAMETER_EXCEPTION;
    }

    c8->colors[0] = bg;
    c8->colors[1] = fg;
    return 0;
}

/**
 * @brief Load palette from the given path into `colors`.
 *
 * The first two lines of the file must each contain a 24-bit hex code,
 * optionally prefixed by `0x`, `x`, or `$`. `colors` is not changed on failure.
 *
 * @param c8 where to store the color codes
 * @param path palette file location
 *
 * @return 0 if success, C8_IO_EXCEPTION or C8_INVALID_PARAMETER_EXCEPTION if failure
 */
int c8_load_palette_f(C8* c8, const char* path) {
    char  buf[64];
    int   colors[2];
    FILE* f = fopen(path, "r");
    if (!f) {
        C8_EXCEPTION(C8_IO_EXCEPTION, "Could not open color palette file: %s", path);
        return C8_IO_EXCEPTION;
    }

    for (int i = 0; i < 2; i++) {
        if (!fgets(buf, sizeof(buf), f)) {
            C8_EXCEPTION(C8_INVALID_PARAMETER_EXCEPTION, "Invalid color palette.");
            fclose(f);
            return C8_INVALID_PARAMETER_EXCEPTION;
        }

        buf[strcspn(buf, "\r\n")] = '\0';
        if ((colors[i] = c8_parse_color(buf, strlen(buf))) == -1) {
            C8_EXCEPTION(C8_INVALID_PARAMETER_EXCEPTION, "Invalid color palette: %s", buf);
            fclose(f);
            return C8_INVALID_PARAMETER_EXCEPTION;
        }
    }

    fclose(f);
    c8->colors[0] = colors[0];
    c8->colors[1] = colors[1];
    return 0;
}

/**
 * @brief Load quirk flags from string
 *
 * Quirk flags are specified as a string of characters, where each character represents a flag:
 * - `c`: clipping quirk
 * - `j`: jumping quirk
 * - `m`: memory quirk
 * - `r`: vertical blank (display wait) quirk
 * - `s`: shifting quirk
 * - `v`: VF reset quirk
 *
 * The given quirks are enabled and all others are disabled, so an empty string
 * disables every quirk. `flags` is not changed on failure.
 *
 * @param c8 where to store flags
 * @param s string to get quirks from
 * @return 0 if success, C8_INVALID_PARAMETER_EXCEPTION if failure
 */
int c8_load_quirks(C8* c8, const char* s) {
    int quirks = 0;

    for (size_t i = 0; i < strlen(s); i++) {
        switch (s[i]) {
        case 'v':
            quirks |= C8_FLAG_QUIRK_VF_RESET;
            break;
        case 'm':
            quirks |= C8_FLAG_QUIRK_MEMORY;
            break;
        case 'c':
            quirks |= C8_FLAG_QUIRK_CLIPPING;
            break;
        case 's':
            quirks |= C8_FLAG_QUIRK_SHIFTING;
            break;
        case 'j':
            quirks |= C8_FLAG_QUIRK_JUMPING;
            break;
        case 'r':
            quirks |= C8_FLAG_QUIRK_VBLANK;
            break;
        default:
            C8_EXCEPTION(C8_INVALID_PARAMETER_EXCEPTION, "Invalid quirk: %c", s[i]);
            return C8_INVALID_PARAMETER_EXCEPTION;
        }
    }

    c8->flags = (c8->flags & ~C8_QUIRKS) | quirks;
    return 0;
}

/**
 * @brief Load a ROM to `c8->mem` at path `addr`.
 *
 * @param c8 `C8` to store the ROM's contents
 * @param addr path to the ROM
 *
 * @return 0 if success, C8_IO_EXCEPTION or C8_INVALID_PARAMETER_EXCEPTION on error.
 */
int c8_load_rom(C8* c8, const char* addr) {
    FILE* f;
    long  size;

    f = fopen(addr, "rb");
    if (!f) {
        C8_EXCEPTION(C8_IO_EXCEPTION, "Could not open ROM file: %s", addr);
        return C8_IO_EXCEPTION;
    }

    /* Get file size */
    if (fseek(f, 0, SEEK_END) != 0 || (size = ftell(f)) < 0) {
        C8_EXCEPTION(C8_IO_EXCEPTION, "Could not get size of ROM file: %s", addr);
        fclose(f);
        return C8_IO_EXCEPTION;
    }
    if (size > (0x1000 - 0x200)) {
        /* File is too big, failure */
        C8_EXCEPTION(C8_INVALID_PARAMETER_EXCEPTION, "ROM file too big: %s", addr);
        fclose(f);
        return C8_INVALID_PARAMETER_EXCEPTION;
    }
    rewind(f);

    /* Read the file into memory */
    unsigned long l = fread(c8->mem + C8_PROG_START, size, 1, f);
    if (l != 1) {
        C8_EXCEPTION(C8_IO_EXCEPTION, "Error occurred while reading ROM file.");
        fclose(f);
        return C8_IO_EXCEPTION;
    }
    fclose(f);
    return 0;
}

/**
 * @brief Main interpreter simulation loop. Exits when `c8->running` is 0.
 *
 * `c8->running` is set to 1 when the loop starts. It may be set to 0 from a
 * signal handler to stop the loop.
 *
 * @param c8 the `C8` to simulate
 * @return 0 if success, exception code on failure
 */
int c8_simulate(C8* c8) {
    int debugRet;
    int ret;
    int result  = 0;
    int step    = 1; // Stop at the next instruction?
    int resumed = 0; // Already stopped at the next instruction?

    srand(time(NULL));

    c8->pc      = C8_PROG_START;
    c8->running = 1;

    if ((ret = c8_validate(c8)) != 0) {
        return ret;
    }

    double nextTick  = c8_get_time();
    double nextFrame = nextTick + C8_FRAME_PERIOD;

    while (c8->running) {
        /* Sleep until the next instruction or frame is due, whichever is first */
        double now      = c8_get_time();
        double deadline = (c8->waitingForDraw || nextFrame < nextTick) ? nextFrame : nextTick;

        if (now < deadline) {
            c8_sleep(deadline - now);
            now = c8_get_time();
        }

        int t = c8_tick(c8->key);

        if (t == -2) {
            /* Quit */
            c8->running = 0;
            continue;
        }

        if (t < -2) {
            /* Failed to get keys */
            result = t;
            break;
        }

        if (c8->waitingForKey && t >= 0) {
            /* Waiting for key and a key was released */
            c8->V[c8->VK]     = t;
            c8->waitingForKey = 0;
        }

        if (now >= nextFrame) {
            /* Update timers and draw */
            if (c8->dt > 0) {
                c8->dt--;
            }

            if (c8->st > 0) {
                c8->st--;

                if (c8->st == 0) {
                    c8_sound_stop();
                }
            }

            if (c8_render(&c8->display, c8->colors) < 0) {
                result = C8_GRAPHICS_EXCEPTION;
                break;
            }

            if (c8->waitingForDraw) {
                c8->waitingForDraw = 0;
                nextTick           = now;
            }

            nextFrame = c8_next_deadline(nextFrame, C8_FRAME_PERIOD, now);
        }

        if (c8->key[16]) {
            /* Enter debug mode */
            c8->flags |= C8_FLAG_DEBUG;
            step = 1;
        }

        if (c8->key[17]) {
            /* Exit debug mode */
            if (C8_DEBUG(c8)) {
                c8->flags ^= C8_FLAG_DEBUG;
            }
        }

        if (c8->waitingForDraw || now < nextTick) {
            /* No instruction is due yet */
            continue;
        }

        nextTick = c8_next_deadline(nextTick, 1.0 / c8->tickSpeed, now);

        if (C8_DEBUG(c8) && (step || (!resumed && c8_has_breakpoint(c8, c8->pc)))) {
            /* Call debug REPL and process return value. The timers are stopped until it returns */
            if (c8->st > 0) {
                c8_sound_stop();
            }

            debugRet = c8_debug_repl(c8);

            if (c8->st > 0 && debugRet != C8_DEBUG_QUIT) {
                c8_sound_play();
            }

            switch (debugRet) {
            case C8_DEBUG_QUIT:
                c8->running = 0;
                continue;
            case C8_DEBUG_CONTINUE:
                step = 0;
                break;
            case C8_DEBUG_STEP:
                step = 1;
                break;
            }

            resumed = 1;
        }

        if (!c8->waitingForKey) {
            /* Not waiting for key, parse next instruction */
            resumed = 0;
            ret     = c8_parse_instruction(c8);

            if (ret < 0) {
                result = ret;
                break;
            }

            c8->pc = (c8->pc + ret) & (C8_MEMSIZE - 1);
        }
    }

    if (c8->st > 0) {
        c8_sound_stop();
    }
    return result;
}

/**
 * @brief Validate the state of the chip8 emulator.
 *
 * @param c8 The C8 emulator instance
 * @return int 0 on success, C8_INVALID_STATE_EXCEPTION on failure
 */
int c8_validate(const C8* c8) {
    if (!c8) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION, "C8 is NULL");
        return C8_INVALID_STATE_EXCEPTION;
    }

    if (c8->pc > C8_MEMSIZE - 2) {
        /* Instructions are 2 bytes, so the last byte is not a valid address either */
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION,
                     "PC out of bounds: 0x%04X > 0x%04X",
                     c8->pc,
                     C8_MEMSIZE - 2)
        return C8_INVALID_STATE_EXCEPTION;
    }

    if (c8->I >= C8_MEMSIZE) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION,
                     "I out of bounds: 0x%04X > 0x%04X",
                     c8->I,
                     C8_MEMSIZE - 1)
        return C8_INVALID_STATE_EXCEPTION;
    }

    if (c8->sp > C8_STACK_SIZE) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION, "SP out of bounds: %d > %d", c8->sp, C8_STACK_SIZE)
        return C8_INVALID_STATE_EXCEPTION;
    }

    for (int i = 0; i < C8_STACK_SIZE; i++) {
        if (c8->stack[i] > C8_MEMSIZE - 2) {
            C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION,
                         "Stack address out of bounds: 0x%04X > 0x%04X",
                         c8->stack[i],
                         C8_MEMSIZE - 2)
            return C8_INVALID_STATE_EXCEPTION;
        }
    }

    if (c8->tickSpeed <= 0) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION,
                     "Clock speed cannot be less than or equal to zero: cs=%d",
                     c8->tickSpeed)
        return C8_INVALID_STATE_EXCEPTION;
    }

    if (c8->VK < 0 || c8->VK >= 16) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION, "VK out of bounds (0x0-0xF): VK=0x%X", c8->VK)
        return C8_INVALID_STATE_EXCEPTION;
    }

    if (c8->mode < C8_MODE_CHIP8 || c8->mode > C8_MODE_SCHIP) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION, "Invalid mode: mode=%d", c8->mode)
        return C8_INVALID_STATE_EXCEPTION;
    }

    if (c8->display.mode != C8_DISPLAYMODE_LOW && c8->display.mode != C8_DISPLAYMODE_HIGH) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION, "Invalid display mode: mode=%d", c8->display.mode)
        return C8_INVALID_STATE_EXCEPTION;
    }

    if (c8->fonts[0] < C8_SMALLFONT_OCTO || c8->fonts[0] > C8_SMALLFONT_FISH
        || c8->fonts[1] < C8_BIGFONT_OCTO || c8->fonts[1] > C8_BIGFONT_FISH) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION,
                     "Invalid fonts: small=%d big=%d",
                     c8->fonts[0],
                     c8->fonts[1])
        return C8_INVALID_STATE_EXCEPTION;
    }

    return 0;
}

/**
 * @brief Get the version of libc8.
 *
 * @return const char* version string
 */
const char*      c8_version(void) { return C8_VERSION; }

C8_STATIC double c8_get_time(void) {
#ifdef _WIN32
    LARGE_INTEGER freq, count;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&count);
    return (double) count.QuadPart / (double) freq.QuadPart;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec * 1e-9;
#endif
}

/**
 * @brief Get the time at which the next instruction or frame is due.
 *
 * Short delays are caught up with. After a longer one (e.g. when stopped in the
 * debugger), the missed time is dropped.
 *
 * @param deadline time at which the current instruction or frame was due
 * @param period seconds between instructions or frames
 * @param now current time
 *
 * @return time at which the next instruction or frame is due
 */
C8_STATIC double c8_next_deadline(double deadline, double period, double now) {
    deadline += period;
    return now - deadline > C8_MAX_LAG ? now + period : deadline;
}

/**
 * @brief Parse a 24-bit hex color code.
 *
 * The code may be prefixed by `0x`, `x`, or `$`, and surrounded by whitespace.
 *
 * @param s string to parse
 * @param len length of `s`
 *
 * @return the color (0-0xFFFFFF), or -1 if `s` is not a valid color code
 */
C8_STATIC int c8_parse_color(const char* s, size_t len) {
    int color = 0;

    while (len > 0 && isspace((unsigned char) s[len - 1])) {
        len--;
    }
    while (len > 0 && isspace((unsigned char) *s)) {
        s++;
        len--;
    }

    if (len > 1 && s[0] == '0' && toupper((unsigned char) s[1]) == 'X') {
        s += 2;
        len -= 2;
    } else if (len > 0 && (*s == '$' || toupper((unsigned char) *s) == 'X')) {
        s++;
        len--;
    }

    if (len == 0) {
        return -1;
    }

    for (size_t i = 0; i < len; i++) {
        int digit = c8_hex_to_int(s[i]);
        if (digit == -1 || (color = (color << 4) | digit) > 0xFFFFFF) {
            return -1;
        }
    }

    return color;
}

/**
 * @brief Sleep for the given number of seconds, or until a signal is received.
 *
 * @param seconds seconds to sleep for
 */
C8_STATIC void c8_sleep(double seconds) {
#ifdef _WIN32
    // Round up, because Sleep(0) does not sleep
    Sleep((DWORD) (seconds * 1000.0) + 1);
#else
    struct timespec ts;
    ts.tv_sec  = (time_t) seconds;
    ts.tv_nsec = (long) ((seconds - ts.tv_sec) * 1e9);
    nanosleep(&ts, NULL);
#endif
}
