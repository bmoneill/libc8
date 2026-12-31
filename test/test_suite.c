// Runs the ROMs of Timendus' CHIP-8 test suite (external/chip8-test-suite) and
// compares the final screens with the ones in data/suite.
//
// Set the C8_SUITE_UPDATE environment variable to write the screens instead of
// comparing them, and check the changes by eye before committing them.

#include <stdint.h>
#include <stdlib.h>
#include <time.h>

#ifdef _WIN32
// Unity's runner generator copies plain #include lines into the runner, even
// ones inside an #ifdef, which would break the build on other systems
#define C8_WINDOWS_H <windows.h>
#include C8_WINDOWS_H
#endif

// c8_simulate runs in real time, so give it a clock that only advances when it
// sleeps. This makes the tests fast and independent of the load on the machine.
static double fake_time; // Seconds

#ifdef _WIN32
static BOOL fake_frequency(LARGE_INTEGER* frequency) {
    frequency->QuadPart = 1000000000;
    return TRUE;
}

static BOOL fake_counter(LARGE_INTEGER* count) {
    count->QuadPart = (LONGLONG) (fake_time * 1e9);
    return TRUE;
}

static void fake_sleep(DWORD ms) { fake_time += ms / 1000.0; }

#define QueryPerformanceFrequency fake_frequency
#define QueryPerformanceCounter   fake_counter
#define Sleep                     fake_sleep
#else
static int fake_clock_gettime(int clock, struct timespec* ts) {
    ts->tv_sec  = (time_t) fake_time;
    ts->tv_nsec = (long) ((fake_time - ts->tv_sec) * 1e9);
    return 0;
}

static int fake_nanosleep(const struct timespec* duration, struct timespec* remaining) {
    // At least 1ns, so that rounding can not stop the clock
    fake_time += duration->tv_sec + (duration->tv_nsec + 1) * 1e-9;
    return 0;
}

#define clock_gettime fake_clock_gettime
#define nanosleep     fake_nanosleep
#endif

// Make CxNN repeatable
#define srand(seed) srand(1)

// chip8.c is included rather than linked so that c8_simulate uses the clock and
// graphics functions defined here. See test_simulate.c.
#include "c8/chip8.c"

#include "unity.h"

#include <stdio.h>
#include <string.h>

// Address the ROMs read to skip their menus
#define PLATFORM_ADDR 0x1FF

#define KEY(k) (1 << (k))

// Quirks of each platform. CHIP-8 and legacy SUPER-CHIP are the defaults of the
// chip8 tool. Modern SUPER-CHIP does not wait for vertical blank
#define CHIP8_QUIRKS        "vmcr"
#define SCHIP_QUIRKS        "csjr"
#define SCHIP_MODERN_QUIRKS "csj"

#define MAX_SCREEN ((C8_HIGH_DISPLAY_WIDTH + 1) * C8_HIGH_DISPLAY_HEIGHT + 1)

typedef struct {
    int frame; // First frame at which these keys are held
    int keys; // Bit mask of held keys
} KeyEvent;

static C8              c8;
static int             frames;
static int             max_frames; // Quit after this many frames
static const KeyEvent* events; // Terminated by a frame of 0
static int             held; // Bit mask of held keys
static int             sound; // Is the sound playing?
static int             final_sound; // Was the sound playing when the run ended?
static int             beeps; // Number of times the sound was started

// These replace the graphics backend of the static library, so all of them have
// to be defined here
int c8_init_graphics(void) { return 0; }

int c8_deinit_graphics(void) { return 0; }

int c8_sound_play(void) {
    sound = 1;
    beeps++;
    return 0;
}

int c8_sound_stop(void) {
    sound = 0;
    return 0;
}

int c8_render(C8_Display* display, int* colors) {
    frames++;
    return 0;
}

int c8_tick(int* key) {
    if (frames >= max_frames) {
        // c8_simulate stops the sound before returning, so remember it now
        final_sound = sound;
        return -2;
    }

    int keys = held;
    for (const KeyEvent* e = events; e && e->frame; e++) {
        if (e->frame <= frames) {
            keys = e->keys;
        }
    }

    // Report one released key at a time, like the graphics backends
    int released = -1;
    for (int k = 0; k < 16; k++) {
        key[k] = (keys >> k) & 1;
        if (released == -1 && (held & KEY(k)) && !key[k]) {
            released = k;
        }
    }
    held = keys;
    return released;
}

void setUp(void) {
    memset(&c8, 0, sizeof(C8));
    frames      = 0;
    events      = NULL;
    held        = 0;
    sound       = 0;
    final_sound = 0;
    beeps       = 0;
    fake_time   = 0;
}

void tearDown(void) {}

/**
 * @brief Run a ROM of the test suite
 *
 * @param rom file name of the ROM
 * @param mode interpreter mode
 * @param quirks quirks to enable (see c8_load_quirks)
 * @param platform platform to select in the ROM's menu, or 0 if it has none
 * @param length number of frames to run
 */
static void run(const char* rom, int mode, const char* quirks, int platform, int length) {
    char path[1024];
    snprintf(path, sizeof(path), "%s/%s", C8_SUITE_DIR, rom);

    c8.mode      = mode;
    c8.tickSpeed = C8_TICK_SPEED;
    TEST_ASSERT_EQUAL_INT(0, c8_load_quirks(&c8, quirks));
    c8_set_fonts(&c8, 0, 0);
    TEST_ASSERT_EQUAL_INT_MESSAGE(0,
                                  c8_load_rom(&c8, path),
                                  "Could not load ROM. Is the submodule checked out?");
    c8.mem[PLATFORM_ADDR] = platform;

    max_frames            = length;
    TEST_ASSERT_EQUAL_INT(0, c8_simulate(&c8));
    TEST_ASSERT_EQUAL_INT_MESSAGE(length, frames, "ROM stopped early");
}

// Draw the display as lines of '#' (on) and '.' (off)
static void draw_screen(char* s) {
    int high   = c8.display.mode == C8_DISPLAYMODE_HIGH;
    int width  = high ? C8_HIGH_DISPLAY_WIDTH : C8_LOW_DISPLAY_WIDTH;
    int height = high ? C8_HIGH_DISPLAY_HEIGHT : C8_LOW_DISPLAY_HEIGHT;

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            *s++ = *c8_get_pixel(&c8.display, x, y) ? '#' : '.';
        }
        *s++ = '\n';
    }
    *s = '\0';
}

// Compare the display with data/suite/<name>.txt
static void assert_screen(const char* name) {
    char actual[MAX_SCREEN];
    char expected[MAX_SCREEN];
    char path[1024];

    draw_screen(actual);
    snprintf(path, sizeof(path), "%s/%s.txt", C8_SUITE_SCREENS, name);

    // Text mode, so that CRLF line endings are accepted on Windows
    int   update = getenv("C8_SUITE_UPDATE") != NULL;
    FILE* f      = fopen(path, update ? "w" : "r");
    TEST_ASSERT_NOT_NULL_MESSAGE(f, path);

    if (update) {
        fputs(actual, f);
        fclose(f);
        return;
    }

    size_t length    = fread(expected, 1, sizeof(expected) - 1, f);
    expected[length] = '\0';
    fclose(f);

    if (strcmp(expected, actual) != 0) {
        printf("Screen does not match %s:\n%s", path, actual);
        TEST_FAIL_MESSAGE(name);
    }
}

void test_chip8_logo(void) {
    run("1-chip8-logo.ch8", C8_MODE_CHIP8, CHIP8_QUIRKS, 0, 60);
    assert_screen("1-chip8-logo");
}

void test_ibm_logo(void) {
    run("2-ibm-logo.ch8", C8_MODE_CHIP8, CHIP8_QUIRKS, 0, 60);
    assert_screen("2-ibm-logo");
}

void test_corax_opcodes(void) {
    run("3-corax+.ch8", C8_MODE_CHIP8, CHIP8_QUIRKS, 0, 300);
    assert_screen("3-corax");
}

void test_flags(void) {
    run("4-flags.ch8", C8_MODE_CHIP8, CHIP8_QUIRKS, 0, 300);
    assert_screen("4-flags");
}

void test_quirks_chip8(void) {
    run("5-quirks.ch8", C8_MODE_CHIP8, CHIP8_QUIRKS, 1, 600);
    assert_screen("5-quirks-chip8");
}

void test_quirks_schip_modern(void) {
    run("5-quirks.ch8", C8_MODE_SCHIP, SCHIP_MODERN_QUIRKS, 2, 600);
    assert_screen("5-quirks-schip-modern");
}

void test_quirks_schip_legacy(void) {
    run("5-quirks.ch8", C8_MODE_SCHIP, SCHIP_QUIRKS, 4, 600);
    assert_screen("5-quirks-schip-legacy");
}

void test_keypad_down(void) {
    static const KeyEvent keys[] = { { 30, KEY(0x1) | KEY(0x6) }, { 0, 0 } };
    events                       = keys;
    run("6-keypad.ch8", C8_MODE_CHIP8, CHIP8_QUIRKS, 1, 90);
    assert_screen("6-keypad-down");
}

void test_keypad_up(void) {
    static const KeyEvent keys[] = { { 30, KEY(0x1) | KEY(0x6) }, { 0, 0 } };
    events                       = keys;
    run("6-keypad.ch8", C8_MODE_CHIP8, CHIP8_QUIRKS, 2, 90);
    assert_screen("6-keypad-up");
}

void test_keypad_getkey(void) {
    static const KeyEvent keys[] = { { 30, KEY(0x5) }, { 60, 0 }, { 0, 0 } };
    events                       = keys;
    run("6-keypad.ch8", C8_MODE_CHIP8, CHIP8_QUIRKS, 3, 120);
    assert_screen("6-keypad-getkey");
}

void test_beep(void) {
    // SOS in morse code is nine beeps, repeated
    run("7-beep.ch8", C8_MODE_CHIP8, CHIP8_QUIRKS, 0, 300);
    TEST_ASSERT_GREATER_OR_EQUAL_INT(9, beeps);
}

void test_beep_manual(void) {
    static const KeyEvent keys[] = { { 300, KEY(0xB) }, { 360, 0 }, { 0, 0 } };
    events                       = keys;
    run("7-beep.ch8", C8_MODE_CHIP8, CHIP8_QUIRKS, 0, 350);
    TEST_ASSERT_TRUE(final_sound);

    setUp();
    events = keys;
    run("7-beep.ch8", C8_MODE_CHIP8, CHIP8_QUIRKS, 0, 450);
    TEST_ASSERT_FALSE(final_sound);
}

// Legacy SUPER-CHIP scrolls by half pixels in low resolution, which is not
// implemented, so there is no test for it
void test_scrolling_schip_lores_modern(void) {
    run("8-scrolling.ch8", C8_MODE_SCHIP, SCHIP_MODERN_QUIRKS, 1, 600);
    assert_screen("8-scrolling-schip-lores-modern");
}

void test_scrolling_schip_hires(void) {
    run("8-scrolling.ch8", C8_MODE_SCHIP, SCHIP_MODERN_QUIRKS, 3, 600);
    assert_screen("8-scrolling-schip-hires");
}
