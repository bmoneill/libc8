// chip8.c is included rather than linked so that c8_simulate uses the graphics
// and debugger functions defined here. Overriding functions of a shared library
// only works on Linux.
#include "c8/chip8.c"

#include "unity.h"

#include <string.h>
#include <time.h>

#define MAX_TICKS 1000
#define MAX_STOPS 8

static C8            c8;
static int           ticks;
static int           max_ticks; // Quit after this many ticks
static int           release_tick; // Tick at which to release a key
static int           renders;
static int           max_renders; // Quit after this many renders
static int           render_result;
static C8_DebugState script[MAX_STOPS]; // Debugger commands
static uint16_t      stops[MAX_STOPS]; // PCs at which the debugger was entered
static uint8_t       stops_v0[MAX_STOPS]; // V0 when the debugger was entered
static int           stop_count;

int                  c8_sound_stop(void) { return 0; }

int                  c8_render(C8_Display* display, int* colors) {
    renders++;
    return render_result;
}

int c8_tick(int* key) {
    ticks++;
    if (ticks > max_ticks || renders >= max_renders) {
        return -2;
    }
    return ticks == release_tick ? 0xA : -1;
}

C8_DebugState c8_debug_repl(C8* c8) {
    if (stop_count == MAX_STOPS) {
        return C8_DEBUG_QUIT;
    }
    stops[stop_count]    = c8->pc;
    stops_v0[stop_count] = c8->V[0];
    return script[stop_count++];
}

static void load(const uint8_t* rom, size_t size) { memcpy(&c8.mem[C8_PROG_START], rom, size); }

void        setUp(void) {
    memset(&c8, 0, sizeof(c8));
    c8.tickSpeed  = 100000;
    ticks         = 0;
    max_ticks     = MAX_TICKS;
    release_tick  = 0;
    renders       = 0;
    max_renders   = MAX_TICKS;
    render_result = 0;
    stop_count    = 0;
    for (int i = 0; i < MAX_STOPS; i++) {
        script[i] = C8_DEBUG_QUIT;
    }
}

void tearDown(void) {}

// ADD V0, 1; ADD V1, 1; JP $200
static const uint8_t count_rom[] = { 0x70, 0x01, 0x71, 0x01, 0x12, 0x00 };

void                 test_c8_simulate_WhereUserQuits(void) {
    load(count_rom, sizeof(count_rom));

    TEST_ASSERT_EQUAL_INT(0, c8_simulate(&c8));
    TEST_ASSERT_EQUAL_INT(0, c8.running);
    TEST_ASSERT_EQUAL_INT(0, stop_count);
    TEST_ASSERT_GREATER_THAN_INT(0, c8.V[0]);
}

void test_c8_simulate_WhereInstructionIsInvalid(void) {
    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, c8_simulate(&c8));
}

void test_c8_simulate_WhereClockSpeedIsInvalid(void) {
    c8.tickSpeed = 0;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_simulate(&c8));
}

void test_c8_simulate_WhereRenderFails(void) {
    load(count_rom, sizeof(count_rom));
    max_ticks     = INT32_MAX;
    render_result = -1;

    TEST_ASSERT_EQUAL_INT(C8_GRAPHICS_EXCEPTION, c8_simulate(&c8));
}

void test_c8_simulate_WhereDebuggerSteps(void) {
    load(count_rom, sizeof(count_rom));
    c8.flags  = C8_FLAG_DEBUG;
    script[0] = C8_DEBUG_STEP;
    script[1] = C8_DEBUG_STEP;

    TEST_ASSERT_EQUAL_INT(0, c8_simulate(&c8));
    TEST_ASSERT_EQUAL_INT(3, stop_count);
    TEST_ASSERT_EQUAL_HEX16(0x200, stops[0]);
    TEST_ASSERT_EQUAL_HEX16(0x202, stops[1]);
    TEST_ASSERT_EQUAL_HEX16(0x204, stops[2]);
}

void test_c8_simulate_WhereDebuggerContinues_WithoutBreakpoint(void) {
    load(count_rom, sizeof(count_rom));
    c8.flags  = C8_FLAG_DEBUG;
    script[0] = C8_DEBUG_CONTINUE;

    TEST_ASSERT_EQUAL_INT(0, c8_simulate(&c8));
    TEST_ASSERT_EQUAL_INT(1, stop_count);
    TEST_ASSERT_GREATER_THAN_INT(1, c8.V[0]);
}

void test_c8_simulate_WhereDebuggerContinues_WithBreakpoint(void) {
    load(count_rom, sizeof(count_rom));
    c8.flags              = C8_FLAG_DEBUG;
    c8.breakpoints[0x204] = 1;
    script[0]             = C8_DEBUG_CONTINUE;
    script[1]             = C8_DEBUG_CONTINUE;
    script[2]             = C8_DEBUG_STEP;

    TEST_ASSERT_EQUAL_INT(0, c8_simulate(&c8));
    TEST_ASSERT_EQUAL_INT(4, stop_count);
    TEST_ASSERT_EQUAL_HEX16(0x200, stops[0]);
    TEST_ASSERT_EQUAL_HEX16(0x204, stops[1]);
    TEST_ASSERT_EQUAL_INT(1, stops_v0[1]);
    TEST_ASSERT_EQUAL_HEX16(0x204, stops[2]);
    TEST_ASSERT_EQUAL_INT(2, stops_v0[2]);
    TEST_ASSERT_EQUAL_HEX16(0x200, stops[3]);
}

void test_c8_simulate_WhereDebuggerContinues_WithBreakpointAtCurrentAddress(void) {
    load(count_rom, sizeof(count_rom));
    c8.flags              = C8_FLAG_DEBUG;
    c8.breakpoints[0x200] = 1;
    script[0]             = C8_DEBUG_CONTINUE;

    TEST_ASSERT_EQUAL_INT(0, c8_simulate(&c8));
    TEST_ASSERT_EQUAL_INT(2, stop_count);
    TEST_ASSERT_EQUAL_HEX16(0x200, stops[1]);
    TEST_ASSERT_EQUAL_INT(1, stops_v0[1]);
}

void test_c8_simulate_WhereDebuggerContinues_WithBreakpointWhileWaitingForKey(void) {
    // LD V0, K; ADD V0, 1; JP $204
    const uint8_t rom[] = { 0xF0, 0x0A, 0x70, 0x01, 0x12, 0x04 };
    load(rom, sizeof(rom));
    c8.flags              = C8_FLAG_DEBUG;
    c8.breakpoints[0x202] = 1;
    script[0]             = C8_DEBUG_CONTINUE;
    script[1]             = C8_DEBUG_CONTINUE;
    release_tick          = MAX_TICKS / 2;

    TEST_ASSERT_EQUAL_INT(0, c8_simulate(&c8));
    TEST_ASSERT_EQUAL_INT(2, stop_count);
    TEST_ASSERT_EQUAL_HEX16(0x202, stops[1]);
    TEST_ASSERT_EQUAL_INT(0xB, c8.V[0]);
}

void test_c8_simulate_WhereWaitingForDraw_DoesNotBusyWait(void) {
#ifdef _WIN32
    TEST_IGNORE_MESSAGE("clock() returns wall time on Windows");
#else
    // DRW V0, V0, 1; JP $200
    const uint8_t rom[] = { 0xD0, 0x01, 0x12, 0x00 };
    load(rom, sizeof(rom));
    c8.flags      = C8_FLAG_QUIRK_VBLANK;
    max_ticks     = INT32_MAX;
    max_renders   = 30;

    double  start = c8_get_time();
    clock_t cpu   = clock();
    TEST_ASSERT_EQUAL_INT(0, c8_simulate(&c8));
    double cpu_time = (double) (clock() - cpu) / CLOCKS_PER_SEC;
    double elapsed  = c8_get_time() - start;

    TEST_ASSERT_TRUE(elapsed > 29 * C8_FRAME_PERIOD);
    TEST_ASSERT_TRUE(cpu_time < elapsed / 4);
#endif
}

void test_c8_next_deadline_WhereDelayIsShort(void) {
    TEST_ASSERT_TRUE(c8_next_deadline(1.0, 0.5, 1.0) == 1.5);
    TEST_ASSERT_TRUE(c8_next_deadline(1.0, 0.5, 1.5625) == 1.5);
}

void test_c8_next_deadline_WhereDelayIsLong(void) {
    TEST_ASSERT_TRUE(c8_next_deadline(1.0, 0.5, 60.0) == 60.5);
}
