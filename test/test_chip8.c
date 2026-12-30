#include "c8/chip8.h"
#include "c8/private/exception.h"
#include "util.c"

#include "unity.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PALETTE_FILE "my_palette.txt"

C8          c8;
char        buf[1024];

static void write_palette(const char* s) {
    FILE* f = fopen(PALETTE_FILE, "wb");
    TEST_ASSERT_NOT_NULL(f);
    fputs(s, f);
    fclose(f);
}

void setUp(void) { memset(&c8, 0, sizeof(c8)); }

void tearDown(void) { memset(c8_exception, 0, sizeof(c8_exception)); }

void test_c8_init_WithValidPath(void) {
    char* path      = get_path("1dcell.ch8");
    C8*   c8_allocd = c8_init(path, 0);
    TEST_ASSERT_NOT_NULL(c8_allocd);
    c8_deinit(c8_allocd);
}

void test_c8_init_WithInvalidPath(void) {
    C8* c8_allocd = c8_init("non_existent.ch8", 0);
    TEST_ASSERT_NULL(c8_allocd);
}

void test_c8_init_WithNullPath(void) {
    C8* c8_allocd = c8_init(NULL, 0);
    TEST_ASSERT_NOT_NULL(c8_allocd);
    c8_deinit(c8_allocd);
}

void test_c8_init_DoesNotChangeInterruptHandler(void) {
    signal(SIGINT, SIG_IGN);
    C8* c8_allocd = c8_init(NULL, 0);
    TEST_ASSERT_TRUE(signal(SIGINT, SIG_DFL) == SIG_IGN);
    free(c8_allocd);
}

void test_c8_load_palette_s_WithValidColorPalette(void) {
    sprintf(buf, "XABCDEF,X123456");
    int result = c8_load_palette_s(&c8, buf);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(0xABCDEF, c8.colors[0]);
    TEST_ASSERT_EQUAL_INT(0x123456, c8.colors[1]);
}

void test_c8_load_palette_s_WithEachPrefix(void) {
    const char* palettes[] = { "0xABCDEF,0x123456",
                               "0Xabcdef,X123456",
                               "$ABCDEF,x123456",
                               "ABCDEF,123456",
                               " xABCDEF , $123456 " };
    for (size_t i = 0; i < sizeof(palettes) / sizeof(palettes[0]); i++) {
        memset(&c8, 0, sizeof(c8));
        strcpy(buf, palettes[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, c8_load_palette_s(&c8, buf), palettes[i]);
        TEST_ASSERT_EQUAL_HEX32_MESSAGE(0xABCDEF, c8.colors[0], palettes[i]);
        TEST_ASSERT_EQUAL_HEX32_MESSAGE(0x123456, c8.colors[1], palettes[i]);
    }
}

void test_c8_load_palette_s_WithInvalidColorPalette(void) {
    sprintf(buf, "blabla,123");
    int result = c8_load_palette_s(&c8, buf);
    TEST_ASSERT_EQUAL_INT(C8_INVALID_PARAMETER_EXCEPTION, result);

    sprintf(buf, "blabla");
    result = c8_load_palette_s(&c8, buf);
    TEST_ASSERT_EQUAL_INT(C8_INVALID_PARAMETER_EXCEPTION, result);
}

void test_c8_load_palette_s_WithInvalidColor(void) {
    const char* palettes[] = { "",        ",",       "x1,",         ",x1",    "x1,x",
                               "x1,0x",   "x1,-5",   "x1,x1000000", "x1,x2z", "x1,x2 3",
                               "x1,0x$2", "x1,x2,3", "999999999,x1" };
    for (size_t i = 0; i < sizeof(palettes) / sizeof(palettes[0]); i++) {
        c8.colors[0] = 1;
        c8.colors[1] = 2;
        strcpy(buf, palettes[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(C8_INVALID_PARAMETER_EXCEPTION,
                                      c8_load_palette_s(&c8, buf),
                                      palettes[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, c8.colors[0], palettes[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(2, c8.colors[1], palettes[i]);
    }
}

void test_c8_load_palette_s_WithInvalidColor_ReportsWholeString(void) {
    strcpy(buf, "x1,zz");
    c8_load_palette_s(&c8, buf);
    TEST_ASSERT_EQUAL_STRING("Invalid color palette: x1,zz", c8_exception);
}

void test_c8_load_palette_f_WithValidColorPalette(void) {
    char* path   = get_path("colors.txt");
    int   result = c8_load_palette_f(&c8, path);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(0xABCDEF, c8.colors[0]);
    TEST_ASSERT_EQUAL_INT(0x123456, c8.colors[1]);
}

void test_c8_load_palette_f_WithEachPrefix(void) {
    const char* palettes[]
        = { "0xABCDEF\n0x123456\n", "xABCDEF\nx123456",       "$ABCDEF\n$123456\n",
            "ABCDEF\n123456\n",     "xABCDEF\r\nx123456\r\n", "0xABCDEF \n0x123456\t\n" };
    for (size_t i = 0; i < sizeof(palettes) / sizeof(palettes[0]); i++) {
        memset(&c8, 0, sizeof(c8));
        write_palette(palettes[i]);
        int result = c8_load_palette_f(&c8, PALETTE_FILE);
        remove(PALETTE_FILE);
        TEST_ASSERT_EQUAL_INT_MESSAGE(0, result, palettes[i]);
        TEST_ASSERT_EQUAL_HEX32_MESSAGE(0xABCDEF, c8.colors[0], palettes[i]);
        TEST_ASSERT_EQUAL_HEX32_MESSAGE(0x123456, c8.colors[1], palettes[i]);
    }
}

void test_c8_load_palette_f_WithInvalidColor(void) {
    const char* palettes[] = { "zzz\nqqq\n", "x1\n", "x1\n\n", "x1\nx1000000\n", "x1\nx2 x3\n" };
    for (size_t i = 0; i < sizeof(palettes) / sizeof(palettes[0]); i++) {
        c8.colors[0] = 1;
        c8.colors[1] = 2;
        write_palette(palettes[i]);
        int result = c8_load_palette_f(&c8, PALETTE_FILE);
        remove(PALETTE_FILE);
        TEST_ASSERT_EQUAL_INT_MESSAGE(C8_INVALID_PARAMETER_EXCEPTION, result, palettes[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, c8.colors[0], palettes[i]);
        TEST_ASSERT_EQUAL_INT_MESSAGE(2, c8.colors[1], palettes[i]);
    }
}

void test_c8_load_palette_f_WithInvalidColorPalette(void) {
    char* path   = get_path("colors-invalid.txt");
    int   result = c8_load_palette_f(&c8, path);
    TEST_ASSERT_EQUAL_INT(C8_INVALID_PARAMETER_EXCEPTION, result);
}

void test_c8_load_palette_f_WithInvalidPath(void) {
    char* path   = "foo.txt";
    int   result = c8_load_palette_f(&c8, path);
    TEST_ASSERT_EQUAL_INT(C8_IO_EXCEPTION, result);
}

void test_c8_load_palette_f_WithEmptyFile(void) {
    char* path   = get_path("empty.txt");
    int   result = c8_load_palette_f(&c8, path);
    TEST_ASSERT_EQUAL_INT(C8_INVALID_PARAMETER_EXCEPTION, result);
}

void test_c8_load_quirks_WithValidQuirks(void) {
    int result = c8_load_quirks(&c8, "vmcsj");
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(C8_FLAG_QUIRK_VF_RESET, c8.flags & C8_FLAG_QUIRK_VF_RESET);
    TEST_ASSERT_EQUAL_INT(C8_FLAG_QUIRK_MEMORY, c8.flags & C8_FLAG_QUIRK_MEMORY);
    TEST_ASSERT_EQUAL_INT(C8_FLAG_QUIRK_CLIPPING, c8.flags & C8_FLAG_QUIRK_CLIPPING);
    TEST_ASSERT_EQUAL_INT(C8_FLAG_QUIRK_JUMPING, c8.flags & C8_FLAG_QUIRK_JUMPING);
    TEST_ASSERT_EQUAL_INT(C8_FLAG_QUIRK_SHIFTING, c8.flags & C8_FLAG_QUIRK_SHIFTING);
}

void test_c8_load_quirks_WithRepeatedQuirk(void) {
    TEST_ASSERT_EQUAL_INT(0, c8_load_quirks(&c8, "vrv"));
    TEST_ASSERT_EQUAL_INT(C8_FLAG_QUIRK_VF_RESET | C8_FLAG_QUIRK_VBLANK, c8.flags);
}

void test_c8_load_quirks_ReplacesEnabledQuirks(void) {
    c8.flags = C8_FLAG_DEBUG | C8_FLAG_QUIRK_VF_RESET | C8_FLAG_QUIRK_MEMORY;
    TEST_ASSERT_EQUAL_INT(0, c8_load_quirks(&c8, "mj"));
    TEST_ASSERT_EQUAL_INT(C8_FLAG_DEBUG | C8_FLAG_QUIRK_MEMORY | C8_FLAG_QUIRK_JUMPING, c8.flags);

    TEST_ASSERT_EQUAL_INT(0, c8_load_quirks(&c8, ""));
    TEST_ASSERT_EQUAL_INT(C8_FLAG_DEBUG, c8.flags);
}

void test_c8_load_quirks_WithInvalidQuirks(void) {
    c8.flags   = C8_FLAG_QUIRK_MEMORY;
    int result = c8_load_quirks(&c8, "vjx");
    TEST_ASSERT_EQUAL_INT(C8_INVALID_PARAMETER_EXCEPTION, result);
    TEST_ASSERT_EQUAL_INT(C8_FLAG_QUIRK_MEMORY, c8.flags);
}

void test_c8_load_rom_WhereFileIsValid(void) {
    char* path   = get_path("1dcell.ch8");
    int   result = c8_load_rom(&c8, path);
    TEST_ASSERT_EQUAL_INT(0, result);
}

void test_c8_load_rom_WhereFileIsTooBig(void) {
    char* path   = get_path("bigrom.ch8");
    int   result = c8_load_rom(&c8, path);
    TEST_ASSERT_EQUAL_INT(C8_INVALID_PARAMETER_EXCEPTION, result);
}

void test_c8_load_rom_WhereFileDoesNotExist(void) {
    char* path   = "non_existent.txt";
    int   result = c8_load_rom(&c8, path);
    TEST_ASSERT_EQUAL_INT(C8_IO_EXCEPTION, result);
}

void test_c8_validate_WithValidC8(void) {
    C8* c8_allocd = c8_init(NULL, 0);
    TEST_ASSERT_EQUAL_INT(0, c8_validate(c8_allocd));
    free(c8_allocd);
}

void test_c8_validate_WithNullC8(void) {
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(NULL));
}

void test_c8_validate_WithInvalidPC(void) {
    C8* c8_allocd = c8_init(NULL, 0);
    c8_allocd->pc = 0xFFFF;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(c8_allocd));
    free(c8_allocd);
}

void test_c8_validate_WithInvalidCS(void) {
    C8* c8_allocd        = c8_init(NULL, 0);

    c8_allocd->tickSpeed = 0;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(c8_allocd));

    c8_allocd->tickSpeed = -1;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(c8_allocd));

    free(c8_allocd);
}

void test_c8_validate_WithInvalidVK(void) {
    C8* c8_allocd = c8_init(NULL, 0);

    c8_allocd->VK = 16;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(c8_allocd));

    c8_allocd->VK = -1;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(c8_allocd));

    free(c8_allocd);
}

void test_c8_validate_WithInvalidMode(void) {
    C8* c8_allocd   = c8_init(NULL, 0);

    c8_allocd->mode = 4;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(c8_allocd));

    c8_allocd->mode = -1;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(c8_allocd));

    free(c8_allocd);
}

void test_c8_validate_WithInvalidDisplayMode(void) {
    C8* c8_allocd           = c8_init(NULL, 0);

    c8_allocd->display.mode = 2;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(c8_allocd));

    c8_allocd->mode = -1;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(c8_allocd));

    free(c8_allocd);
}

void test_c8_version(void) { TEST_ASSERT_EQUAL_STRING(C8_VERSION, c8_version()); }
