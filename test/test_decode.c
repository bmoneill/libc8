#include "c8/common.h"
#include "c8/decode.h"
#include "c8/private/exception.h"
#include "util.c"

#include "unity.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define FORMAT_A(a)                        ((a << 12) & 0xF000)
#define FORMAT_X(x)                        ((x << 8) & 0x0F00)
#define FORMAT_Y(y)                        ((y << 4) & 0x00F0)
#define FORMAT_B(b)                        (b & 0x000F)
#define FORMAT_KK(kk)                      (kk & 0x00FF)
#define FORMAT_NNN(nnn)                    (nnn & 0x0FFF)
#define BUILD_INSTRUCTION_AXYB(a, x, y, b) (FORMAT_A(a) | FORMAT_X(x) | FORMAT_Y(y) | FORMAT_B(b))

#define BUILD_INSTRUCTION_AXKK(a, x, kk) (FORMAT_A(a) | FORMAT_X(x) | FORMAT_KK(kk))

#define BUILD_INSTRUCTION_ANNN(a, nnn) (FORMAT_A(a) | FORMAT_NNN(nnn))

#define SHOULD_PARSE(expected, ins)                                                                \
    TEST_ASSERT_EQUAL_STRING(expected, c8_decode_instruction(ins, label_map));

uint16_t    label_map[C8_MEMSIZE];
char        buf[64];

int         x     = 0;
int         y     = 0;
int         kk    = 0;
int         b     = 0;
int         nnn   = 0;
const int   label = 1;

uint8_t     big_rom[C8_MEMSIZE - C8_PROG_START + 1];
char        text[0x20000];

extern void c8_find_labels(const uint8_t*, int, uint16_t*);

void        setUp(void) {
    srand(time(NULL));
    memset(label_map, 0, sizeof(label_map));
    x   = rand() % 0xF;
    y   = rand() % 0xF;
    kk  = rand() % 0xFF;
    b   = rand() % 0xF;
    nnn = rand() % 0xFFF;
}

void tearDown(void) {}

// Assert that both streams have the same contents and end together
static void assert_streams_equal(FILE* expected, FILE* actual) {
    int c;
    do {
        c = fgetc(expected);
        TEST_ASSERT_EQUAL_INT(c, fgetc(actual));
    } while (c != EOF);
}

// Decode the given bytes and store the output in `text`
static int decode_bytes(const uint8_t* rom, int size, int args) {
    FILE* f = fopen("rom.ch8", "wb");
    fwrite(rom, 1, size, f);
    fclose(f);

    FILE* input  = fopen("rom.ch8", "rb");
    FILE* output = fopen("output.txt", "w");
    int   ret    = c8_decode(input, output, args);
    fclose(input);
    fclose(output);

    f                                         = fopen("output.txt", "r");
    text[fread(text, 1, sizeof(text) - 1, f)] = '\0';
    fclose(f);
    return ret;
}

void test_c8_decode_WithDefineLabels_WithPrintAddresses(void) {
    FILE* input  = fopen(get_path("1dcell.ch8"), "rb");
    FILE* output = fopen("output.txt", "w");
    TEST_ASSERT_EQUAL_INT(
        0,
        c8_decode(input, output, C8_DECODE_DEFINE_LABELS | C8_DECODE_PRINT_ADDRESSES));
    fclose(input);
    fclose(output);

    FILE* expected = fopen(get_path("1dcell_dis_al.txt"), "r");
    FILE* actual   = fopen("output.txt", "r");
    assert_streams_equal(expected, actual);
    fclose(expected);
    fclose(actual);
}

void test_c8_decode_WithDefineLabels_WithoutPrintAddresses(void) {
    FILE* input  = fopen(get_path("1dcell.ch8"), "rb");
    FILE* output = fopen("output.txt", "w");
    TEST_ASSERT_EQUAL_INT(0, c8_decode(input, output, C8_DECODE_DEFINE_LABELS));
    fclose(input);
    fclose(output);

    FILE* expected = fopen(get_path("1dcell_dis_l.txt"), "r");
    FILE* actual   = fopen("output.txt", "r");
    assert_streams_equal(expected, actual);
    fclose(expected);
    fclose(actual);
}

void test_c8_decode_WithoutDefineLabels_WithPrintAddresses(void) {
    FILE* input  = fopen(get_path("1dcell.ch8"), "rb");
    FILE* output = fopen("output.txt", "w");
    TEST_ASSERT_EQUAL_INT(0, c8_decode(input, output, C8_DECODE_PRINT_ADDRESSES));
    fclose(input);
    fclose(output);

    FILE* expected = fopen(get_path("1dcell_dis_a.txt"), "r");
    FILE* actual   = fopen("output.txt", "r");
    assert_streams_equal(expected, actual);
    fclose(expected);
    fclose(actual);
}

void test_c8_decode_WithoutDefineLabels_WithoutPrintAddresses(void) {
    FILE* input  = fopen(get_path("1dcell.ch8"), "rb");
    FILE* output = fopen("output.txt", "w");
    TEST_ASSERT_EQUAL_INT(0, c8_decode(input, output, 0));
    fclose(input);
    fclose(output);

    FILE* expected = fopen(get_path("1dcell_dis.txt"), "r");
    FILE* actual   = fopen("output.txt", "r");
    assert_streams_equal(expected, actual);
    fclose(expected);
    fclose(actual);
}

void test_c8_decode_WhereInputIsEmpty(void) {
    TEST_ASSERT_EQUAL_INT(0, decode_bytes(big_rom, 0, C8_DECODE_DEFINE_LABELS));
    TEST_ASSERT_EQUAL_STRING("", text);
}

void test_c8_decode_WhereInputSizeIsOdd(void) {
    const uint8_t rom[] = { 0x00, 0xE0, 0x12 };

    TEST_ASSERT_EQUAL_INT(0, decode_bytes(rom, sizeof(rom), 0));
    TEST_ASSERT_EQUAL_STRING("CLS\n.DB 0x12\n", text);

    TEST_ASSERT_EQUAL_INT(0, decode_bytes(rom, sizeof(rom), C8_DECODE_PRINT_ADDRESSES));
    TEST_ASSERT_EQUAL_STRING("200: CLS\n202: .DB 0x12\n", text);
}

void test_c8_decode_WhereTargetIsOdd(void) {
    const uint8_t rom[] = { 0x12, 0x03, 0x00, 0xE0, 0x12, 0x02 };

    TEST_ASSERT_EQUAL_INT(
        0,
        decode_bytes(rom, sizeof(rom), C8_DECODE_DEFINE_LABELS | C8_DECODE_PRINT_ADDRESSES));
    TEST_ASSERT_EQUAL_STRING("200: JP label2\n"
                             "label1:\n"
                             "202: .DB 0x00\n"
                             "label2:\n"
                             "203: .DB 0xE0\n"
                             "204: JP label1\n",
                             text);
}

void test_c8_decode_WhereTargetIsProgramStart(void) {
    const uint8_t rom[] = { 0x00, 0xE0, 0x12, 0x00 };

    TEST_ASSERT_EQUAL_INT(0, decode_bytes(rom, sizeof(rom), C8_DECODE_DEFINE_LABELS));
    TEST_ASSERT_EQUAL_STRING("label1:\nCLS\nJP label1\n", text);
}

void test_c8_decode_WhereTargetIsOutsideRom(void) {
    // Before the start, at the end, past the end
    const uint8_t rom[] = { 0x11, 0xFF, 0x22, 0x06, 0xAF, 0xFF };

    TEST_ASSERT_EQUAL_INT(0, decode_bytes(rom, sizeof(rom), C8_DECODE_DEFINE_LABELS));
    TEST_ASSERT_EQUAL_STRING("JP $1FF\nCALL $206\nLD I, $FFF\n", text);
}

void test_c8_decode_WhereInputDoesNotStartAtBeginningOfFile(void) {
    const uint8_t rom[] = { 0xFF, 0xFF, 0xFF, 0x00, 0xE0, 0x12, 0x00 };

    FILE*         f     = fopen("rom.ch8", "wb");
    fwrite(rom, 1, sizeof(rom), f);
    fclose(f);

    FILE* input  = fopen("rom.ch8", "rb");
    FILE* output = fopen("output.txt", "w");
    fseek(input, 3, SEEK_SET);
    TEST_ASSERT_EQUAL_INT(0, c8_decode(input, output, C8_DECODE_DEFINE_LABELS));
    fclose(input);
    fclose(output);

    f                                         = fopen("output.txt", "r");
    text[fread(text, 1, sizeof(text) - 1, f)] = '\0';
    fclose(f);
    TEST_ASSERT_EQUAL_STRING("label1:\nCLS\nJP label1\n", text);
}

void test_c8_decode_WhereInputIsMaximumSize(void) {
    int size = C8_MEMSIZE - C8_PROG_START;

    // Every instruction jumps to the last byte
    for (int i = 0; i < size; i += 2) {
        big_rom[i]     = 0x1F;
        big_rom[i + 1] = 0xFF;
    }

    TEST_ASSERT_EQUAL_INT(0, decode_bytes(big_rom, size, C8_DECODE_DEFINE_LABELS));

    const char* end = "JP label1\n.DB 0x1F\nlabel1:\n.DB 0xFF\n";
    TEST_ASSERT_EQUAL_STRING(end, text + strlen(text) - strlen(end));
}

void test_c8_decode_WhereInputIsTooBig(void) {
    TEST_ASSERT_EQUAL_INT(C8_INVALID_PARAMETER_EXCEPTION,
                          decode_bytes(big_rom, sizeof(big_rom), C8_DECODE_DEFINE_LABELS));
    TEST_ASSERT_EQUAL_STRING("", text);

    TEST_ASSERT_EQUAL_INT(C8_INVALID_PARAMETER_EXCEPTION,
                          decode_bytes(big_rom, sizeof(big_rom), 0));
    TEST_ASSERT_EQUAL_STRING("", text);
}

void test_c8_decode_WhereOutputIsNotWritable(void) {
    FILE* input  = fopen(get_path("1dcell.ch8"), "rb");
    FILE* output = fopen(get_path("1dcell_dis.txt"), "r");
    TEST_ASSERT_EQUAL_INT(C8_IO_EXCEPTION, c8_decode(input, output, 0));
    fclose(input);
    fclose(output);
}

void test_c8_find_labels_WhereMoreThan255Labels(void) {
    // Jumps in reverse order, each target is used twice
    const int count = 300;
    for (int i = 0; i < 2 * count; i++) {
        int to             = C8_PROG_START + 2 * (count - 1 - i % count);
        big_rom[2 * i]     = 0x10 | (to >> 8);
        big_rom[2 * i + 1] = to & 0xFF;
    }

    c8_find_labels(big_rom, 4 * count, label_map);

    for (int i = 0; i < C8_MEMSIZE; i++) {
        int idx      = i - C8_PROG_START;
        int expected = idx >= 0 && idx < 2 * count && idx % 2 == 0 ? idx / 2 + 1 : 0;
        TEST_ASSERT_EQUAL_INT(expected, label_map[i]);
    }

    // The labels are also written with their full number
    TEST_ASSERT_EQUAL_INT(0, decode_bytes(big_rom, 4 * count, C8_DECODE_DEFINE_LABELS));
    TEST_ASSERT_NOT_NULL(strstr(text, "label1:\nJP label300\nlabel2:\nJP label299\n"));
    TEST_ASSERT_NOT_NULL(strstr(text, "label300:\nJP label1\nJP label300\n"));
}

void test_c8_decode_instruction_WhereInstructionIsCLS(void) { SHOULD_PARSE("CLS", 0x00E0); }

void test_c8_decode_instruction_WhereInstructionIsRET(void) { SHOULD_PARSE("RET", 0x00EE); }

void test_c8_decode_instruction_WhereInstructionIsSCD(void) {
    uint16_t ins = 0x00C0 | b;

    sprintf(buf, "SCD 0x%01X", b);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsSCR(void) { SHOULD_PARSE("SCR", 0x00FB); }

void test_c8_decode_instruction_WhereInstructionIsSCL(void) { SHOULD_PARSE("SCL", 0x00FC); }

void test_c8_decode_instruction_WhereInstructionIsEXIT(void) { SHOULD_PARSE("EXIT", 0x00FD); }

void test_c8_decode_instruction_WhereInstructionIsLOW(void) { SHOULD_PARSE("LOW", 0x00FE); }

void test_c8_decode_instruction_WhereInstructionIsHIGH(void) { SHOULD_PARSE("HIGH", 0x00FF); }

void test_c8_decode_instruction_WhereInstructionIsJPNNN(void) {
    int ins        = BUILD_INSTRUCTION_ANNN(1, nnn);
    label_map[nnn] = 0;

    sprintf(buf, "JP $%03X", nnn);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsJPNNN_WithLabel(void) {
    int ins        = BUILD_INSTRUCTION_ANNN(1, nnn);
    label_map[nnn] = label;

    sprintf(buf, "JP label%d", label);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsCALL(void) {
    int ins        = BUILD_INSTRUCTION_ANNN(2, nnn);
    label_map[nnn] = 0;

    sprintf(buf, "CALL $%03X", nnn);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsCALL_WithLabel(void) {
    int ins        = BUILD_INSTRUCTION_ANNN(2, nnn);
    label_map[nnn] = label;

    sprintf(buf, "CALL label%d", label);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsSEXKK(void) {
    int ins = BUILD_INSTRUCTION_AXKK(3, x, kk);

    sprintf(buf, "SE V%01X, 0x%02X", x, kk);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsSNEXKK(void) {
    int ins = BUILD_INSTRUCTION_AXKK(4, x, kk);

    sprintf(buf, "SNE V%01X, 0x%02X", x, kk);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsSEXY(void) {
    int ins = BUILD_INSTRUCTION_AXYB(5, x, y, 0);

    sprintf(buf, "SE V%01X, V%01X", x, y);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDXKK(void) {
    int ins = BUILD_INSTRUCTION_AXKK(6, x, kk);

    sprintf(buf, "LD V%01X, 0x%02X", x, kk);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsADDXKK(void) {
    int ins = BUILD_INSTRUCTION_AXKK(7, x, kk);

    sprintf(buf, "ADD V%01X, 0x%02X", x, kk);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDXY(void) {
    int ins = BUILD_INSTRUCTION_AXYB(8, x, y, 0);

    sprintf(buf, "LD V%01X, V%01X", x, y);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsORXY(void) {
    int ins = BUILD_INSTRUCTION_AXYB(8, x, y, 1);

    sprintf(buf, "OR V%01X, V%01X", x, y);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsANDXY(void) {
    int ins = BUILD_INSTRUCTION_AXYB(8, x, y, 2);

    sprintf(buf, "AND V%01X, V%01X", x, y);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsXORXY(void) {
    int ins = BUILD_INSTRUCTION_AXYB(8, x, y, 3);

    sprintf(buf, "XOR V%01X, V%01X", x, y);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsADDXY(void) {
    int ins = BUILD_INSTRUCTION_AXYB(8, x, y, 4);

    sprintf(buf, "ADD V%01X, V%01X", x, y);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsSUBXY(void) {
    int ins = BUILD_INSTRUCTION_AXYB(8, x, y, 5);

    sprintf(buf, "SUB V%01X, V%01X", x, y);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsSHRXY(void) {
    int ins = BUILD_INSTRUCTION_AXYB(8, x, y, 6);

    sprintf(buf, "SHR V%01X, V%01X", x, y);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsSUBNXY(void) {
    int ins = BUILD_INSTRUCTION_AXYB(8, x, y, 7);

    sprintf(buf, "SUBN V%01X, V%01X", x, y);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsSHLXY(void) {
    int ins = BUILD_INSTRUCTION_AXYB(8, x, y, 0xE);

    sprintf(buf, "SHL V%01X, V%01X", x, y);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsSNEXY(void) {
    int ins = BUILD_INSTRUCTION_AXYB(9, x, y, 0);

    sprintf(buf, "SNE V%01X, V%01X", x, y);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDINNN(void) {
    int ins        = BUILD_INSTRUCTION_ANNN(0xA, nnn);
    label_map[nnn] = 0;

    sprintf(buf, "LD I, $%03X", nnn);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDINNN_WithLabel(void) {
    int ins        = BUILD_INSTRUCTION_ANNN(0xA, nnn);
    label_map[nnn] = label;

    sprintf(buf, "LD I, label%d", label);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsJPV0NNN(void) {
    int ins        = BUILD_INSTRUCTION_ANNN(0xB, nnn);
    label_map[nnn] = 0;

    sprintf(buf, "JP V0, $%03X", nnn);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsJPV0NNN_WithLabel(void) {
    int ins        = BUILD_INSTRUCTION_ANNN(0xB, nnn);
    label_map[nnn] = label;

    sprintf(buf, "JP V0, label%d", label);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsRNDXKK(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xC, x, kk);

    sprintf(buf, "RND V%01X, 0x%02X", x, kk);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsDRWXYB(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXYB(0xD, x, y, b);

    sprintf(buf, "DRW V%01X, V%01X, 0x%01X", x, y, b);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsSKPX(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xE, x, 0x9E);

    sprintf(buf, "SKP V%01X", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsSKNPX(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xE, x, 0xA1);

    sprintf(buf, "SKNP V%01X", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDXDT(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x07);

    sprintf(buf, "LD V%01X, DT", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDXK(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x0A);

    sprintf(buf, "LD V%01X, K", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDDTX(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x15);

    sprintf(buf, "LD DT, V%01X", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDSTX(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x18);

    sprintf(buf, "LD ST, V%01X", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsADDIX(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x1E);

    sprintf(buf, "ADD I, V%01X", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDFX(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x29);

    sprintf(buf, "LD F, V%01X", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDHFX(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x30);

    sprintf(buf, "LD HF, V%01X", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDBX(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x33);

    sprintf(buf, "LD B, V%01X", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDIPX(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x55);

    sprintf(buf, "LD [I], V%01X", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDXIP(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x65);

    sprintf(buf, "LD V%01X, [I]", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDRX(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x75);

    sprintf(buf, "LD R, V%01X", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_decode_instruction_WhereInstructionIsLDXR(void) {
    uint16_t ins = BUILD_INSTRUCTION_AXKK(0xF, x, 0x85);

    sprintf(buf, "LD V%01X, R", x);
    SHOULD_PARSE(buf, ins);
}

void test_c8_jump(void) {
    int a[4] = { 0x1, 0x2, 0xa, 0xb };
    for (int i = 0; i < 4; i++) {
        uint16_t ins = BUILD_INSTRUCTION_ANNN(a[i], 123);
        TEST_ASSERT_EQUAL_INT(123, c8_jump(ins));
    }

    uint16_t ins = BUILD_INSTRUCTION_ANNN(0x0, 123);
    TEST_ASSERT_EQUAL_INT(0, c8_jump(ins));
}
