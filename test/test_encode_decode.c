#include "c8/common.h"
#include "c8/decode.h"
#include "c8/encode.h"
#include "c8/private/symbol.h"

#include "unity.h"

#include "util.c"

#include <stdio.h>

void setUp(void) {}
void tearDown(void) {}

// Encode `s` to `out`, which has to fit a whole ROM
static int encode(const char* s, uint8_t* out) {
    return c8_encode(s, out, C8_MEMSIZE - C8_PROG_START, 0);
}

// Decode `rom` with labels, encode the result, assert that the bytes are the same
static void assert_round_trip(const uint8_t* rom, int size) {
    static char    text[0x20000];
    static uint8_t bytecode[C8_MEMSIZE - C8_PROG_START];

    FILE*          f = fopen("roundtrip.ch8", "wb");
    fwrite(rom, 1, size, f);
    fclose(f);

    FILE* input  = fopen("roundtrip.ch8", "rb");
    FILE* output = fopen("roundtrip.txt", "w");
    TEST_ASSERT_EQUAL_INT(0, c8_decode(input, output, C8_DECODE_DEFINE_LABELS));
    fclose(input);
    fclose(output);

    f                                         = fopen("roundtrip.txt", "r");
    text[fread(text, 1, sizeof(text) - 1, f)] = '\0';
    fclose(f);

    TEST_ASSERT_EQUAL_INT(size, encode(text, bytecode));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(rom, bytecode, size);
}

void test_round_trip_Where1dcell(void) {
    uint8_t rom[C8_MEMSIZE];
    FILE*   f    = fopen(get_path("1dcell.ch8"), "rb");
    int     size = fread(rom, 1, sizeof(rom), f);
    fclose(f);

    TEST_ASSERT_EQUAL_INT(150, size);
    assert_round_trip(rom, size);
}

void test_round_trip_WhereTargetIsOdd(void) {
    const uint8_t rom[] = { 0x12, 0x05, 0x22, 0x01, 0x00, 0xE0, 0xA2, 0x07, 0xB2, 0x09 };
    assert_round_trip(rom, sizeof(rom));
}

void test_round_trip_WhereTargetIsProgramStart(void) {
    const uint8_t rom[] = { 0x00, 0xE0, 0x12, 0x00 };
    assert_round_trip(rom, sizeof(rom));
}

void test_round_trip_WhereTargetIsOutsideRom(void) {
    const uint8_t rom[] = { 0x11, 0xFF, 0x22, 0x06, 0xAF, 0xFF };
    assert_round_trip(rom, sizeof(rom));
}

void test_round_trip_WhereSizeIsOdd(void) {
    const uint8_t rom[]        = { 0x00, 0xE0, 0x12 };
    const uint8_t lastTarget[] = { 0x12, 0x04, 0x22, 0x03, 0x12 };
    assert_round_trip(rom, sizeof(rom));
    assert_round_trip(lastTarget, sizeof(lastTarget));
}

void test_encode_decode(void) {
    uint8_t bytecode[2];
    char asm[32];
    uint16_t output;

    // Decode and encode, assert output is the same
    for (int i = 0; i <= 0xFFFF; i++) {
        bytecode[0] = 0;
        bytecode[1] = 0;
        sprintf(asm, "%s\n", c8_decode_instruction(i, NULL));
        c8_encode(asm, bytecode, sizeof(bytecode), 0);
        output = bytecode[0] << 8 | bytecode[1];
        TEST_ASSERT_EQUAL_UINT16(i, output);
    }
}
