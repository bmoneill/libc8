#include "c8/font.h"
#include "c8/private/exception.h"
#include "c8/private/instruction.h"

#include "unity.h"
#include "util.c"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define FORMAT_A(a)     ((a << 12) & 0xF000)
#define FORMAT_X(x)     ((x << 8) & 0x0F00)
#define FORMAT_Y(y)     ((y << 4) & 0x00F0)
#define FORMAT_B(b)     (b & 0x000F)
#define FORMAT_KK(kk)   (kk & 0x00FF)
#define FORMAT_NNN(nnn) (nnn & 0x0FFF)

// clang-format off
#define INSERT_INSTRUCTION(pc, a)                                                                  \
    c8.mem[pc]     = (((a) >> 8) & 0xFF);                                                          \
    c8.mem[pc + 1] = ((a) & 0xFF);
// clang-format on

#define BUILD_INSTRUCTION_AXYB(a, x, y, b) (FORMAT_A(a) | FORMAT_X(x) | FORMAT_Y(y) | FORMAT_B(b))
#define BUILD_INSTRUCTION_AXKK(a, x, kk)   (FORMAT_A(a) | FORMAT_X(x) | FORMAT_KK(kk))
#define BUILD_INSTRUCTION_ANNN(a, nnn)     (FORMAT_A(a) | FORMAT_NNN(nnn))

#define AXKK(a, x, kk)   INSERT_INSTRUCTION(pc, BUILD_INSTRUCTION_AXKK(a, x, kk))
#define ANNN(a, nnn)     INSERT_INSTRUCTION(pc, BUILD_INSTRUCTION_ANNN(a, nnn))
#define AXYB(a, x, y, b) INSERT_INSTRUCTION(pc, BUILD_INSTRUCTION_AXYB(a, x, y, b))

C8             c8;
uint8_t        x   = 0;
uint8_t        y   = 0;
uint8_t        kk  = 0;
uint8_t        b   = 0;
uint8_t        vx  = 0;
uint8_t        vy  = 0;
uint16_t       nnn = 0;
const uint16_t pc  = 0x200;

extern int     c8_base_instruction(C8*, uint16_t, uint8_t);
extern int     c8_bitwise_instruction(C8*, uint16_t, uint8_t, uint8_t, uint8_t);
extern int     c8_key_instruction(C8*, uint16_t, uint8_t, uint8_t);
extern int     c8_misc_instruction(C8*, uint16_t, uint8_t, uint8_t);

extern int     c8_i_scd_b(C8*, uint8_t);

/* base (00kk) instructions */
extern int c8_i_cls(C8*);
extern int c8_i_ret(C8*);
extern int c8_i_scr(C8*);
extern int c8_i_scl(C8*);
extern int c8_i_exit(C8*);
extern int c8_i_low(C8*);
extern int c8_i_high(C8*);

extern int c8_i_jp_nnn(C8*, uint16_t);
extern int c8_i_call_nnn(C8*, uint16_t);
extern int c8_i_se_vx_kk(C8*, uint8_t, uint8_t);
extern int c8_i_sne_vx_kk(C8*, uint8_t, uint8_t);
extern int c8_i_se_vx_vy(C8*, uint8_t, uint8_t);
extern int c8_i_ld_vx_kk(C8*, uint8_t, uint8_t);
extern int c8_i_add_vx_kk(C8*, uint8_t, uint8_t);

/* bitwise (8xyb) instructions */
extern int c8_i_ld_vx_vy(C8*, uint8_t, uint8_t);
extern int c8_i_or_vx_vy(C8*, uint8_t, uint8_t);
extern int c8_i_and_vx_vy(C8*, uint8_t, uint8_t);
extern int c8_i_xor_vx_vy(C8*, uint8_t, uint8_t);
extern int c8_i_add_vx_vy(C8*, uint8_t, uint8_t);
extern int c8_i_sub_vx_vy(C8*, uint8_t, uint8_t);
extern int c8_i_shr_vx_vy(C8*, uint8_t, uint8_t);
extern int c8_i_subn_vx_vy(C8*, uint8_t, uint8_t);
extern int c8_i_shl_vx_vy(C8*, uint8_t, uint8_t);

extern int c8_i_sne_vx_vy(C8*, uint8_t, uint8_t);
extern int c8_i_ld_i_nnn(C8*, uint16_t);
extern int c8_i_jp_v0_nnn(C8*, uint16_t);
extern int c8_i_rnd_vx_kk(C8*, uint8_t, uint8_t);
extern int c8_i_drw_vx_vy_b(C8*, uint8_t, uint8_t, uint8_t);

/* key (Ex00) instructions */
extern int c8_i_skp_vx(C8*, uint8_t);
extern int c8_i_sknp_vx(C8*, uint8_t);

/* misc (Fxkk) instructions */
extern int c8_i_ld_vx_dt(C8*, uint8_t);
extern int c8_i_ld_vx_k(C8*, uint8_t);
extern int c8_i_ld_dt_vx(C8*, uint8_t);
extern int c8_i_ld_st_vx(C8*, uint8_t);
extern int c8_i_add_i_vx(C8*, uint8_t);
extern int c8_i_ld_f_vx(C8*, uint8_t);
extern int c8_i_ld_hf_vx(C8*, uint8_t);
extern int c8_i_ld_b_vx(C8*, uint8_t);
extern int c8_i_ld_ip_vx(C8*, uint8_t);
extern int c8_i_ld_vx_ip(C8*, uint8_t);
extern int c8_i_ld_r_vx(C8*, uint8_t);
extern int c8_i_ld_vx_r(C8*, uint8_t);

void       setUp(void) {
    srand(time(NULL));
    /* clear c8_t */
    memset(&c8, 0, sizeof(C8));
    c8.pc = 0x200;
    c8.I  = 0x300;

    for (int i = 0; i < 16; i++) {
        c8.mem[c8.I + i] = rand() & 0xFF;
    }

    x   = (rand() % 0xF);
    y   = (rand() % 0xF);
    kk  = (rand() % 0x100);
    b   = (rand() % 0x10);
    vx  = (rand() % 0x100);
    vy  = (rand() % 0x100);
    nnn = (rand() % 0x1000);

    /* Ensure x and y are never the same and never 0xF */
    if (x == y) {
        x++;
        x = 0xF ? 0 : x + 1;
        if (x == y) {
            y = y == 0xE ? 0 : y + 1;
        }
    }
}

void tearDown(void) {}

void test_c8_parse_instruction_WhereInstructionIsCLS(void) {
    INSERT_INSTRUCTION(pc, 0x00E0);

    x %= C8_HIGH_DISPLAY_WIDTH * C8_HIGH_DISPLAY_HEIGHT;
    y %= C8_HIGH_DISPLAY_WIDTH * C8_HIGH_DISPLAY_HEIGHT;
    c8.display.p[x] = 1;
    c8.display.p[y] = 1;

    int ret         = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(0, c8.display.p[x]);
    TEST_ASSERT_EQUAL_UINT8(0, c8.display.p[y]);
}

void test_c8_parse_instruction_WhereInstructionIsRET(void) {
    INSERT_INSTRUCTION(pc, 0x00EE)

    c8.sp       = 1;
    c8.stack[0] = nnn;

    int ret     = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT16(nnn, c8.pc);
    TEST_ASSERT_EQUAL_UINT8(0, c8.sp);
}

void test_c8_parse_instruction_WhereInstructionIsRET_WhereSPIsZero(void) {
    INSERT_INSTRUCTION(pc, 0x00EE)

    c8.sp   = 0;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(C8_STACK_UNDERFLOW_EXCEPTION, ret);
}

void test_c8_parse_instruction_WhereInstructionIsSCD_InCHIP8Mode(void) {
    AXYB(0, 0, 0xC, b);
    c8.mode         = C8_MODE_CHIP8;

    c8.display.p[0] = 1;

    REDIRECT_STDERR;
    int ret = c8_parse_instruction(&c8);
    RESTORE_STDERR;

    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, ret);
    TEST_ASSERT_EQUAL_UINT8(1, c8.display.p[0]);
#ifdef LINUX
    TEST_ASSERT_NOT_EMPTY(stdio_buffer);
#endif
}

static void run_resolution_change(uint16_t in, uint8_t from, uint8_t to, uint8_t pixel) {
    c8.mode         = C8_MODE_SCHIP;
    c8.display.mode = from;
    memset(c8.display.p, 1, sizeof(c8.display.p));
    INSERT_INSTRUCTION(c8.pc, in);

    TEST_ASSERT_EQUAL_INT(2, c8_parse_instruction(&c8));
    TEST_ASSERT_EQUAL_UINT8(to, c8.display.mode);
    TEST_ASSERT_EACH_EQUAL_UINT8(pixel, c8.display.p, sizeof(c8.display.p));
}

void test_c8_parse_instruction_WhereInstructionIsHIGH_InLowDisplayMode(void) {
    run_resolution_change(0x00FF, C8_DISPLAYMODE_LOW, C8_DISPLAYMODE_HIGH, 0);
}

void test_c8_parse_instruction_WhereInstructionIsLOW_InHighDisplayMode(void) {
    run_resolution_change(0x00FE, C8_DISPLAYMODE_HIGH, C8_DISPLAYMODE_LOW, 0);
}

void test_c8_parse_instruction_WhereInstructionIsHIGH_InHighDisplayMode(void) {
    run_resolution_change(0x00FF, C8_DISPLAYMODE_HIGH, C8_DISPLAYMODE_HIGH, 1);
}

static int  hookCalls;

static void count_hook(void) { hookCalls++; }

void        test_c8_parse_instruction_WhereInstructionIsSCHIP_InCHIP8Mode_CallsExceptionHook(void) {
    c8.mode          = C8_MODE_CHIP8;
    hookCalls        = 0;
    c8_exceptionHook = count_hook;
    INSERT_INSTRUCTION(c8.pc, 0x00FF);

    int ret          = c8_parse_instruction(&c8);
    c8_exceptionHook = NULL;

    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, ret);
    TEST_ASSERT_EQUAL_INT(1, hookCalls);
}

void test_c8_parse_instruction_WhereInstructionIsSCD_InSCHIPMode_InLowDisplayMode(void) {
    AXYB(0, 0, 0xC, b);
    c8.mode         = C8_MODE_SCHIP;
    c8.display.mode = C8_DISPLAYMODE_LOW;

    /* Give every row a different value */
    for (int i = 0; i < C8_LOW_DISPLAY_HEIGHT; i++) {
        memset(c8.display.p + i * C8_LOW_DISPLAY_WIDTH, i + 1, C8_LOW_DISPLAY_WIDTH);
    }

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);

    for (int i = 0; i < C8_LOW_DISPLAY_HEIGHT; i++) {
        TEST_ASSERT_EACH_EQUAL_UINT8(i < b ? 0 : i - b + 1,
                                     c8.display.p + i * C8_LOW_DISPLAY_WIDTH,
                                     C8_LOW_DISPLAY_WIDTH);
    }
}

void test_c8_parse_instruction_WhereInstructionIsSCD_InSCHIPMode_InHighDisplayMode(void) {
    AXYB(0, 0, 0xC, b);
    c8.mode         = C8_MODE_SCHIP;
    c8.display.mode = C8_DISPLAYMODE_HIGH;

    memset(c8.display.p, 1, C8_HIGH_DISPLAY_WIDTH * b);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);

    for (int i = 0; i < C8_HIGH_DISPLAY_WIDTH * b; i++) {
        TEST_ASSERT_EQUAL_UINT8(0, c8.display.p[i]);
    }

    for (int i = C8_HIGH_DISPLAY_WIDTH * b; i < (C8_HIGH_DISPLAY_WIDTH * b) * 2; i++) {
        TEST_ASSERT_EQUAL_UINT8(1, c8.display.p[i]);
    }
}

void test_c8_parse_instruction_WhereInstructionIsSCR_InCHIP8Mode(void) {
    INSERT_INSTRUCTION(pc, 0x00FB);
    c8.mode = C8_MODE_CHIP8;

    REDIRECT_STDERR;
    int ret = c8_parse_instruction(&c8);
    RESTORE_STDERR;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, ret);
#ifdef LINUX
    TEST_ASSERT_NOT_EMPTY(stdio_buffer);
#endif
}

void test_c8_parse_instruction_WhereInstructionIsSCR_InSCHIPMode_InLowDisplayMode(void) {
    INSERT_INSTRUCTION(pc, 0x00FB);
    c8.mode         = C8_MODE_SCHIP;
    c8.display.mode = C8_DISPLAYMODE_LOW;
    memset(c8.display.p, 1, C8_LOW_DISPLAY_WIDTH * C8_LOW_DISPLAY_HEIGHT);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);

    for (int y = 0; y < C8_LOW_DISPLAY_HEIGHT; y++) {
        for (int x = 0; x < 4; x++) {
            TEST_ASSERT_EQUAL_UINT8(0, c8.display.p[y * C8_LOW_DISPLAY_WIDTH + x]);
        }
    }
}

void test_c8_parse_instruction_WhereInstructionIsSCR_InSCHIPMode_InHighDisplayMode(void) {
    INSERT_INSTRUCTION(pc, 0x00FB);
    c8.mode         = C8_MODE_SCHIP;
    c8.display.mode = C8_DISPLAYMODE_HIGH;
    memset(c8.display.p, 1, C8_HIGH_DISPLAY_WIDTH * C8_HIGH_DISPLAY_HEIGHT);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);

    for (int y = 0; y < C8_HIGH_DISPLAY_HEIGHT; y++) {
        for (int x = 0; x < 4; x++) {
            TEST_ASSERT_EQUAL_UINT8(0, c8.display.p[y * C8_HIGH_DISPLAY_WIDTH + x]);
        }
    }
}

void test_c8_parse_instruction_WhereInstructionIsSCL_InSCHIPMode_InLowDisplayMode(void) {
    INSERT_INSTRUCTION(pc, 0x00FC);
    c8.mode         = C8_MODE_SCHIP;
    c8.display.mode = C8_DISPLAYMODE_LOW;

    memset(c8.display.p, 1, C8_LOW_DISPLAY_WIDTH * C8_LOW_DISPLAY_HEIGHT);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);

    for (int y = 0; y < C8_LOW_DISPLAY_HEIGHT; y++) {
        for (int x = C8_LOW_DISPLAY_WIDTH - 4; x < C8_LOW_DISPLAY_WIDTH; x++) {
            TEST_ASSERT_EQUAL_UINT8(0, c8.display.p[y * C8_LOW_DISPLAY_WIDTH + x]);
        }
    }
}

void test_c8_parse_instruction_WhereInstructionIsSCL_InSCHIPMode_InHighDisplayMode(void) {
    INSERT_INSTRUCTION(pc, 0x00FC);
    c8.mode         = C8_MODE_SCHIP;
    c8.display.mode = C8_DISPLAYMODE_HIGH;

    memset(c8.display.p, 1, C8_HIGH_DISPLAY_WIDTH * C8_HIGH_DISPLAY_HEIGHT);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);

    for (int y = 0; y < C8_HIGH_DISPLAY_HEIGHT; y++) {
        for (int x = C8_HIGH_DISPLAY_WIDTH - 4; x < C8_HIGH_DISPLAY_WIDTH; x++) {
            TEST_ASSERT_EQUAL_UINT8(0, c8.display.p[y * C8_HIGH_DISPLAY_WIDTH + x]);
        }
    }
}

void test_c8_parse_instruction_WhereInstructionIsEXIT_InCHIP8Mode(void) {
    INSERT_INSTRUCTION(pc, 0x00FD);
    c8.mode = C8_MODE_CHIP8;

    REDIRECT_STDERR;
    int ret = c8_parse_instruction(&c8);
    RESTORE_STDERR;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, ret);
#ifdef LINUX
    TEST_ASSERT_NOT_EMPTY(stdio_buffer);
#endif
}

void test_c8_parse_instruction_WhereInstructionIsEXIT_InSCHIPMode(void) {
    INSERT_INSTRUCTION(pc, 0x00FD);
    c8.mode = C8_MODE_SCHIP;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(0, c8.running);
}

void test_c8_parse_instruction_WhereInstructionIsLOW_InCHIP8Mode(void) {
    INSERT_INSTRUCTION(pc, 0x00FE);
    c8.mode = C8_MODE_CHIP8;

    REDIRECT_STDERR;
    int ret = c8_parse_instruction(&c8);
    RESTORE_STDERR;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, ret);
#ifdef LINUX
    TEST_ASSERT_NOT_EMPTY(stdio_buffer);
#endif
}

void test_c8_parse_instruction_WhereInstructionIsLOW_InSCHIPMode(void) {
    INSERT_INSTRUCTION(pc, 0x00FE);
    c8.mode         = C8_MODE_SCHIP;

    c8.display.mode = C8_DISPLAYMODE_HIGH;

    int ret         = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(C8_DISPLAYMODE_LOW, c8.display.mode);
}

void test_c8_parse_instruction_WhereInstructionIsHIGH_InCHIP8Mode(void) {
    INSERT_INSTRUCTION(pc, 0x00FF);
    c8.mode = C8_MODE_CHIP8;

    REDIRECT_STDERR;
    int ret = c8_parse_instruction(&c8);
    RESTORE_STDERR;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, ret);
#ifdef LINUX
    TEST_ASSERT_NOT_EMPTY(stdio_buffer);
#endif
}

void test_c8_parse_instruction_WhereInstructionIsHIGH_InSCHIPMode(void) {
    INSERT_INSTRUCTION(pc, 0x00FF);
    c8.mode         = C8_MODE_SCHIP;

    c8.display.mode = C8_DISPLAYMODE_LOW;

    int ret         = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(C8_DISPLAYMODE_HIGH, c8.display.mode);
}

void test_c8_parse_instruction_WhereInstructionIsJPNNN(void) {
    ANNN(0x1, nnn);

    c8.sp   = 0;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_UINT16(nnn, c8.pc);
    TEST_ASSERT_EQUAL_UINT8(0, c8.sp);
}

void test_c8_parse_instruction_WhereInstructionIsCALL(void) {
    ANNN(0x2, x);

    int old = c8.pc;
    c8.sp   = 0;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_UINT16(x, c8.pc);
    TEST_ASSERT_EQUAL_UINT8(1, c8.sp);
    TEST_ASSERT_EQUAL_UINT16(old, c8.stack[0]);
}

void test_c8_parse_instruction_WhereInstructionIsCALL_WhereSPIs16(void) {
    ANNN(0x2, nnn);

    c8.sp   = 16;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(C8_STACK_OVERFLOW_EXCEPTION, ret);
}

void test_c8_parse_instruction_WhereInstructionIsCALL_WhereSPIs15(void) {
    ANNN(0x2, nnn);

    c8.sp   = 15;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_UINT16(nnn, c8.pc);
    TEST_ASSERT_EQUAL_UINT8(16, c8.sp);
    TEST_ASSERT_EQUAL_UINT16(pc, c8.stack[15]);
}

void test_c8_parse_instruction_WhereInstructionIsSEXKK_WhereVXEqualsKK(void) {
    AXKK(0x3, x, kk);

    c8.V[x] = kk;
    INSERT_INSTRUCTION(pc, BUILD_INSTRUCTION_AXKK(0x3, x, kk));

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsSEXKK_WhereVXDoesNotEqualKK(void) {
    AXKK(0x3, x, (vx + 1));

    c8.V[x] = vx;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsSNEXKK_WhereVXEqualsKK(void) {
    AXKK(0x4, x, kk);

    c8.V[x] = kk;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsSNEXKK_WhereVXDoesNotEqualKK(void) {
    AXKK(0x4, x, kk);

    c8.V[x] = ((uint8_t) kk) + 1;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsSEXY_WhereVsAreEqual(void) {
    AXYB(0x5, x, y, 0);

    c8.V[x] = kk;
    c8.V[y] = kk;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsSEXY_WhereVsAreNotEqual(void) {
    AXYB(0x5, x, y, 0);

    c8.V[x] = vx;
    c8.V[y] = (vx + 1) % 0x100;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsLDXKK(void) {
    AXKK(0x6, x, kk);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(kk, c8.V[x]);
}

void test_c8_parse_instruction_WhereInstructionIsADDXKK(void) {
    AXKK(0x7, x, kk);
    c8.V[x] = vx;
    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vx + kk, c8.V[x]);
}

void test_c8_parse_instruction_WhereInstructionIsLDXY(void) {
    AXYB(0x8, x, y, 0);

    c8.V[y] = kk;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(c8.V[x], c8.V[y]);
}

void test_c8_parse_instruction_WhereInstructionIsORXY(void) {
    AXYB(0x8, x, y, 1);

    c8.V[x] = vx;
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vx | vy, c8.V[x]);
}

void test_c8_parse_instruction_WhereInstructionIsANDXY(void) {
    AXYB(0x8, x, y, 2);

    c8.V[x] = vx;
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vx & vy, c8.V[x]);
}

void test_c8_parse_instruction_WhereInstructionIsXORXY(void) {
    AXYB(0x8, x, y, 3);

    c8.V[x] = vx;
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vx ^ vy, c8.V[x]);
}

void test_c8_parse_instruction_WhereInstructionIsADDXY_WithCarry(void) {
    AXYB(0x8, x, y, 4);

    vx      = (vx % 127) + 128;
    vy      = (vy % 127) + 128;
    c8.V[x] = vx;
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vx + vy, c8.V[x]);
    TEST_ASSERT_EQUAL_UINT8(1, c8.V[0xF]);
}

void test_c8_parse_instruction_WhereInstructionIsADDXY_WithoutCarry(void) {
    AXYB(0x8, x, y, 4);

    vx %= 127;
    vy %= 127;
    c8.V[x] = vx;
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vx + vy, c8.V[x]);
    TEST_ASSERT_EQUAL_UINT8(0, c8.V[0xF]);
}

void test_c8_parse_instruction_WhereInstructionIsSUBXY_WithBorrow(void) {
    AXYB(0x8, x, y, 5);

    vx &= 0x7F;
    vy      = (vy & 0x7F) + 128;
    c8.V[x] = vx;
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vx - vy, c8.V[x]);
    TEST_ASSERT_EQUAL_UINT8(0, c8.V[0xF]);
}

void test_c8_parse_instruction_WhereInstructionIsSUBXY_WithoutBorrow(void) {
    AXYB(0x8, x, y, 5);

    vx = (vx & 0x7F) + 128;
    vy &= 0x7F;
    c8.V[x] = vx;
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vx - vy, c8.V[x]);
    TEST_ASSERT_EQUAL_UINT8(1, c8.V[0xF]);
}

void test_c8_parse_instruction_WhereInstructionIsSHRXY_WithFlag(void) {
    AXYB(0x8, x, y, 6);

    vy      = 0x3; // b11
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vy >> 1, c8.V[x]);
    TEST_ASSERT_EQUAL_UINT8(1, c8.V[0xF]);
}

void test_c8_parse_instruction_WhereInstructionIsSHRXY_WithoutFlag(void) {
    AXYB(0x8, x, y, 6);

    vy      = 0xFC; // b11111100
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8((vy >> 1), c8.V[x]);
    TEST_ASSERT_EQUAL_UINT8(0, c8.V[0xF]);
}

void test_c8_parse_instruction_WhereInstructionIsSUBNXY_WithFlag(void) {
    AXYB(0x8, x, y, 7);

    vx      = 200;
    vy      = 128;
    c8.V[x] = vx;
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vy - vx, c8.V[x]);
    TEST_ASSERT_EQUAL_UINT8(0, c8.V[0xF]);
}

void test_c8_parse_instruction_WhereInstructionIsSUBNXY_WithoutFlag(void) {
    AXYB(0x8, x, y, 7);

    vx      = 128;
    vy      = 200;
    c8.V[x] = vx;
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vy - vx, c8.V[x]);
    TEST_ASSERT_EQUAL_UINT8(1, c8.V[0xF]);
}

void test_c8_parse_instruction_WhereInstructionIsSUBNXY_WhereVsAreEqual(void) {
    AXYB(0x8, x, y, 7);

    c8.V[x] = vx;
    c8.V[y] = vx;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(0, c8.V[x]);
    TEST_ASSERT_EQUAL_UINT8(1, c8.V[0xF]);
}

void test_c8_parse_instruction_WhereInstructionIsSHLXY_WithFlag(void) {
    AXYB(0x8, x, y, 0xE);

    vy      = 0x80; // b10000000
    c8.V[y] = vy;

    printf("%d %d\n", x, y);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vy << 1, c8.V[x]);
    TEST_ASSERT_EQUAL_UINT8(1, c8.V[0xF]);
}

void test_c8_parse_instruction_WhereInstructionIsSHLXY_WithoutFlag(void) {
    AXYB(0x8, x, y, 0xE);

    vy      = 0xF; // b00001111
    c8.V[y] = vy;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(vy << 1, c8.V[x]);
    TEST_ASSERT_EQUAL_UINT8(0, c8.V[0xF]);
}

void test_c8_parse_instruction_WhereInstructionIsSNEXY_WhereVsAreEqual(void) {
    AXYB(9, x, y, 0);

    c8.V[x] = vx;
    c8.V[y] = vx;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsSNEXY_WhereVsAreNotEqual(void) {
    AXYB(9, x, y, 0);

    c8.V[x] = vx;
    c8.V[y] = vx + 1;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsLDINNN(void) {
    ANNN(0xA, nnn);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT16(nnn, c8.I);
}

void test_c8_parse_instruction_WhereInstructionIsJPV0NNN(void) {
    ANNN(0xB, nnn);

    c8.V[0] = kk;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_UINT8(0, c8.sp);
    TEST_ASSERT_EQUAL_UINT16((kk + nnn) & 0xFFF, c8.pc);
}

void test_c8_parse_instruction_WhereInstructionIsRNDXKK(void) {
    if (kk == 0) {
        kk++;
    }
    AXKK(0xC, x, kk);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_LESS_OR_EQUAL_UINT8(kk, c8.V[x]);
}

void test_c8_parse_instruction_WhereInstructionIsSKPV_WhereKeyIsPressed(void) {
    AXKK(0xE, x, 0x9E);

    c8.V[x]   = y;
    c8.key[y] = 1;

    int ret   = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsSKPV_WhereKeyIsNotPressed(void) {
    AXKK(0xE, x, 0x9E);

    c8.V[x]   = y;
    c8.key[y] = 0;

    int ret   = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsSKNPV_WhereKeyIsPressed(void) {
    AXKK(0xE, x, 0xA1);

    c8.V[x]   = y;
    c8.key[y] = 1;

    int ret   = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsSKNPV_WhereKeyIsNotPressed(void) {
    AXKK(0xE, x, 0xA1);

    c8.V[x]   = y;
    c8.key[y] = 0;

    int ret   = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
}

void test_c8_parse_instruction_WhereInstructionIsLDXDT(void) {
    AXKK(0xF, x, 0x07);

    c8.dt   = y;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(y, c8.V[x]);
}

void test_c8_parse_instruction_WhereInstructionIsLDXK(void) {
    AXKK(0xF, x, 0x0A);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_INT(x, c8.VK);
    TEST_ASSERT_EQUAL_INT(1, c8.waitingForKey);
}

void test_c8_parse_instruction_WhereInstructionIsLDDTX(void) {
    AXKK(0xF, x, 0x15);

    if (y < 2) {
        y += 2;
    }
    c8.V[x] = y;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(y, c8.dt);
}

void test_c8_parse_instruction_WhereInstructionIsLDSTX(void) {
    AXKK(0xF, x, 0x18);

    if (y < 2) {
        y += 2;
    }
    c8.V[x] = y;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(y, c8.st);
}

/* The placeholder sound functions leave their name in c8_exception, other backends do not */
void test_c8_parse_instruction_WhereInstructionIsLDSTX_WhereSoundStarts(void) {
    AXKK(0xF, x, 0x18);

    c8.V[x] = 2;
    memset(c8_exception, 0, C8_EXCEPTION_MESSAGE_SIZE);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(2, c8.st);
#ifdef NO_GRAPHICS
    TEST_ASSERT_NOT_NULL(strstr(c8_exception, "c8_sound_play"));
#endif
}

void test_c8_parse_instruction_WhereInstructionIsLDSTX_WhereSoundIsPlaying(void) {
    AXKK(0xF, x, 0x18);

    c8.st   = 1;
    c8.V[x] = 2;
    memset(c8_exception, 0, C8_EXCEPTION_MESSAGE_SIZE);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(2, c8.st);
    TEST_ASSERT_EQUAL_STRING("", c8_exception);
}

void test_c8_parse_instruction_WhereInstructionIsLDSTX_WhereSoundStops(void) {
    AXKK(0xF, x, 0x18);

    c8.st   = 1;
    c8.V[x] = 0;
    memset(c8_exception, 0, C8_EXCEPTION_MESSAGE_SIZE);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(0, c8.st);
#ifdef NO_GRAPHICS
    TEST_ASSERT_NOT_NULL(strstr(c8_exception, "c8_sound_stop"));
#endif
}

void test_c8_parse_instruction_WhereInstructionIsADDIX(void) {
    AXKK(0xF, x, 0x1E);

    c8.V[x] = y;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(y, c8.I);
}

void test_c8_parse_instruction_WhereInstructionIsLDFX(void) {
    AXKK(0xF, x, 0x29);

    c8.V[x] = y;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT16(C8_FONT_START + (y * 5), c8.I);
}

void test_c8_parse_instruction_WhereInstructionIsLDHFX_InCHIP8Mode(void) {
    AXKK(0xF, x, 0x30);
    c8.mode = C8_MODE_CHIP8;

    c8.V[x] = y;

    REDIRECT_STDERR;
    int ret = c8_parse_instruction(&c8);
    RESTORE_STDERR;

    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, ret);
#ifdef LINUX
    TEST_ASSERT_NOT_EMPTY(stdio_buffer);
#endif
}

void test_c8_parse_instruction_WhereInstructionIsLDHFX_InSCHIPMode(void) {
    AXKK(0xF, x, 0x30);
    c8.mode = C8_MODE_SCHIP;

    c8.V[x] = y;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT16(C8_HIGH_FONT_START + (y * 10), c8.I);
}

void test_c8_parse_instruction_WhereInstructionIsLDBX(void) {
    AXKK(0xF, x, 0x33);

    c8.V[x] = kk;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(kk / 100, c8.mem[c8.I]);
    TEST_ASSERT_EQUAL_UINT8((kk / 10) % 10, c8.mem[c8.I + 1]);
    TEST_ASSERT_EQUAL_UINT8(kk % 10, c8.mem[c8.I + 2]);
}

void test_c8_parse_instruction_WhereInstructionIsLDIPX(void) {
    AXKK(0xF, x, 0x55);

    c8.I = 0x300;

    for (int i = 0; i < 16; i++) {
        c8.V[i] = rand() % 0x100;
    }

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    for (int i = 0; i < x; i++) {
        TEST_ASSERT_EQUAL_UINT8(c8.mem[c8.I + i], c8.V[i]);
    }
}

void test_c8_parse_instruction_WhereInstructionIsLDXIP(void) {
    AXKK(0xF, x, 0x65);

    c8.I = 0x300;
    for (int i = 0; i < x; i++) {
        c8.mem[c8.I + i] = (uint8_t) rand();
    }

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    for (int i = 0; i < x; i++) {
        TEST_ASSERT_EQUAL_UINT8(c8.V[i], c8.mem[c8.I + i]);
    }
}

void test_c8_parse_instruction_WhereInstructionIsLDRX_InCHIP8Mode(void) {
    AXKK(0xF, x, 0x75);
    c8.mode = C8_MODE_CHIP8;

    REDIRECT_STDERR;
    int ret = c8_parse_instruction(&c8);
    RESTORE_STDERR;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, ret);
#ifdef LINUX
    TEST_ASSERT_NOT_EMPTY(stdio_buffer);
#endif
}

void test_c8_parse_instruction_WhereInstructionIsLDRX_InSCHIPMode(void) {
    x %= 8;
    AXKK(0xF, x, 0x75);
    c8.mode = C8_MODE_SCHIP;

    for (int i = 0; i < 8; i++) {
        c8.V[i] = 0x30 + i;
    }

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    for (int i = 0; i < 8; i++) {
        TEST_ASSERT_EQUAL_UINT8(i <= x ? c8.V[i] : 0, c8.R[i]);
    }
}

void test_c8_parse_instruction_WhereInstructionIsLDXR_InCHIP8Mode(void) {
    AXKK(0xF, x, 0x85);
    c8.mode = C8_MODE_CHIP8;

    REDIRECT_STDERR;
    int ret = c8_parse_instruction(&c8);
    RESTORE_STDERR;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, ret);
#ifdef LINUX
    TEST_ASSERT_NOT_EMPTY(stdio_buffer);
#endif
}

void test_c8_parse_instruction_WhereInstructionIsLDXR_InSCHIPMode(void) {
    x %= 8;
    AXKK(0xF, x, 0x85);
    c8.mode = C8_MODE_SCHIP;

    for (int i = 0; i < 8; i++) {
        c8.R[i] = 0x30 + i;
    }

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    for (int i = 0; i < 8; i++) {
        TEST_ASSERT_EQUAL_UINT8(i <= x ? c8.R[i] : 0, c8.V[i]);
    }
}

void test_c8_parse_instruction_WhereInstructionIsLDRX_WhereXIsOutOfBounds(void) {
    AXKK(0xF, 8, 0x75);
    c8.mode = C8_MODE_SCHIP;

    memset(c8.V, 1, 16);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, ret);
    TEST_ASSERT_EACH_EQUAL_UINT8(0, c8.R, 8);
}

void test_c8_parse_instruction_WhereInstructionIsLDXR_WhereXIsOutOfBounds(void) {
    AXKK(0xF, 8, 0x85);
    c8.mode = C8_MODE_SCHIP;

    memset(c8.R, 1, 8);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, ret);
    TEST_ASSERT_EACH_EQUAL_UINT8(0, c8.V, 16);
}

void test_c8_parse_instruction_WherePCIsLastByte(void) {
    c8.pc         = 0xFFF;
    c8.mem[0xFFF] = 0x60;
    c8.mem[0]     = kk;

    int ret       = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(kk, c8.V[0]);
}

void test_c8_parse_instruction_WherePCIsOutOfBounds(void) {
    c8.pc     = C8_MEMSIZE;
    c8.mem[0] = 0x60;
    c8.mem[1] = kk;

    int ret   = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(kk, c8.V[0]);
    TEST_ASSERT_EQUAL_UINT16(0, c8.pc);
}

void test_c8_parse_instruction_WhereInstructionIsRET_WhereSPIsOutOfBounds(void) {
    INSERT_INSTRUCTION(pc, 0x00EE)

    c8.sp   = C8_STACK_SIZE + 1;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(C8_STACK_OVERFLOW_EXCEPTION, ret);
}

void test_c8_parse_instruction_WhereInstructionIsJPV0NNN_WhereTargetIsOutOfBounds(void) {
    ANNN(0xB, 0xFFF);

    c8.V[0] = 0xFF;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(0, ret);
    TEST_ASSERT_EQUAL_UINT16(0x0FE, c8.pc);
}

void test_c8_parse_instruction_WhereInstructionIsADDIX_WhereIOverflows(void) {
    AXKK(0xF, x, 0x1E);

    c8.I    = 0xFFF;
    c8.V[x] = 2;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT16(1, c8.I);
}

void test_c8_parse_instruction_WhereInstructionIsLDBX_WhereIIsLastByte(void) {
    AXKK(0xF, x, 0x33);

    c8.I    = 0xFFF;
    c8.V[x] = 123;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(1, c8.mem[0xFFF]);
    TEST_ASSERT_EQUAL_UINT8(2, c8.mem[0]);
    TEST_ASSERT_EQUAL_UINT8(3, c8.mem[1]);
    TEST_ASSERT_EQUAL_UINT8(0, c8.R[0]);
}

void test_c8_parse_instruction_WhereInstructionIsLDIPX_WhereIIsLastByte(void) {
    AXKK(0xF, 0xF, 0x55);

    c8.I = 0xFFF;
    for (int i = 0; i < 16; i++) {
        c8.V[i] = i + 1;
    }

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(1, c8.mem[0xFFF]);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(&c8.V[1], &c8.mem[0], 15);
    TEST_ASSERT_EACH_EQUAL_UINT8(0, c8.R, 8);
}

void test_c8_parse_instruction_WhereInstructionIsLDXIP_WhereIIsLastByte(void) {
    AXKK(0xF, 0xF, 0x65);

    c8.I          = 0xFFF;
    c8.mem[0xFFF] = 1;
    for (int i = 0; i < 15; i++) {
        c8.mem[i] = i + 2;
    }

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(1, c8.V[0]);
    TEST_ASSERT_EQUAL_UINT8_ARRAY(&c8.mem[0], &c8.V[1], 15);
}

void test_c8_parse_instruction_WhereInstructionIsDRW_WhereIIsLastByte(void) {
    AXYB(0xD, 0, 1, 2);

    c8.I          = 0xFFF;
    c8.mem[0xFFF] = 0x80;
    c8.mem[0]     = 0x40;

    int ret       = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(1, *c8_get_pixel(&c8.display, 0, 0));
    TEST_ASSERT_EQUAL_UINT8(1, *c8_get_pixel(&c8.display, 1, 1));
}

static int count_pixels(void) {
    int count = 0;
    for (size_t i = 0; i < sizeof(c8.display.p); i++) {
        count += c8.display.p[i];
    }
    return count;
}

void test_c8_parse_instruction_WhereInstructionIsDRW0_InCHIP8Mode(void) {
    AXYB(0xD, 0, 1, 0);
    c8.mode = C8_MODE_CHIP8;
    memset(&c8.mem[c8.I], 0xFF, 32);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_INT(0, count_pixels());
}

void test_c8_parse_instruction_WhereInstructionIsDRW0_InSCHIPMode_InLowDisplayMode(void) {
    AXYB(0xD, 0, 1, 0);
    c8.mode         = C8_MODE_SCHIP;
    c8.display.mode = C8_DISPLAYMODE_LOW;
    memset(&c8.mem[c8.I], 0xFF, 32);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(0, c8.V[0xF]);
    TEST_ASSERT_EQUAL_INT(8 * 16, count_pixels());
    TEST_ASSERT_EQUAL_UINT8(1, *c8_get_pixel(&c8.display, 7, 15));

    /* Drawing it again erases it */
    ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT8(1, c8.V[0xF]);
    TEST_ASSERT_EQUAL_INT(0, count_pixels());
}

void test_c8_parse_instruction_WhereInstructionIsDRW0_InSCHIPMode_InHighDisplayMode(void) {
    AXYB(0xD, 0, 1, 0);
    c8.mode         = C8_MODE_SCHIP;
    c8.display.mode = C8_DISPLAYMODE_HIGH;
    memset(&c8.mem[c8.I], 0, 32);
    c8.mem[c8.I]      = 0x80; // (0, 0)
    c8.mem[c8.I + 1]  = 0x01; // (15, 0)
    c8.mem[c8.I + 30] = 0x40; // (1, 15)
    c8.mem[c8.I + 31] = 0x02; // (14, 15)

    int ret           = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_INT(4, count_pixels());
    TEST_ASSERT_EQUAL_UINT8(1, *c8_get_pixel(&c8.display, 0, 0));
    TEST_ASSERT_EQUAL_UINT8(1, *c8_get_pixel(&c8.display, 15, 0));
    TEST_ASSERT_EQUAL_UINT8(1, *c8_get_pixel(&c8.display, 1, 15));
    TEST_ASSERT_EQUAL_UINT8(1, *c8_get_pixel(&c8.display, 14, 15));
}

void test_c8_parse_instruction_WhereInstructionIsDRW0_WithClipping(void) {
    AXYB(0xD, 0, 1, 0);
    c8.mode  = C8_MODE_SCHIP;
    c8.flags = C8_FLAG_QUIRK_CLIPPING;
    c8.V[0]  = 60;
    c8.V[1]  = 24;
    memset(&c8.mem[c8.I], 0xFF, 32);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_INT(4 * 8, count_pixels());
    TEST_ASSERT_EQUAL_UINT8(1, *c8_get_pixel(&c8.display, 63, 31));
}

void test_c8_parse_instruction_WhereInstructionIsDRW0_WithoutClipping(void) {
    AXYB(0xD, 0, 1, 0);
    c8.mode = C8_MODE_SCHIP;
    c8.V[0] = 60;
    c8.V[1] = 24;
    memset(&c8.mem[c8.I], 0xFF, 32);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_INT(8 * 16, count_pixels());
    TEST_ASSERT_EQUAL_UINT8(1, *c8_get_pixel(&c8.display, 3, 7));
}

void test_c8_parse_instruction_WhereInstructionIsDRW_WithClipping_WhereStartIsOffScreen(void) {
    AXYB(0xD, 0, 1, 2);
    c8.flags = C8_FLAG_QUIRK_CLIPPING;
    c8.V[0]  = 64 + 60;
    c8.V[1]  = 32 + 31;
    memset(&c8.mem[c8.I], 0xFF, 2);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_INT(4, count_pixels());
    TEST_ASSERT_EQUAL_UINT8(1, *c8_get_pixel(&c8.display, 60, 31));
}

void test_c8_parse_instruction_WhereInstructionIsLDHFX_WhereVxIsNotADigit(void) {
    AXKK(0xF, x, 0x30);
    c8.mode = C8_MODE_SCHIP;

    c8.V[x] = 0xF2;

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(2, ret);
    TEST_ASSERT_EQUAL_UINT16(C8_HIGH_FONT_START + (2 * 10), c8.I);
}

void test_c8_parse_instruction_WhereInstructionIsXOCHIP_InSCHIPMode(void) {
    const uint16_t ins[] = { 0x00D1, 0x5012, 0x5013, 0xF000, 0xF101, 0xF002, 0xF13A };
    c8.mode              = C8_MODE_SCHIP;

    for (size_t i = 0; i < sizeof(ins) / sizeof(ins[0]); i++) {
        INSERT_INSTRUCTION(pc, ins[i]);
        TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, c8_parse_instruction(&c8));
        TEST_ASSERT_EQUAL_UINT16(pc, c8.pc);
    }
}

void test_c8_parse_instruction_WhereInstructionIsSNEXY_WhereBIsNotZero(void) {
    AXYB(9, x, y, 1);

    int ret = c8_parse_instruction(&c8);
    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, ret);
}
