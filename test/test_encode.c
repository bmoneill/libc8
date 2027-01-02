#include "c8/common.h"
#include "c8/encode.h"
#include "c8/private/exception.h"
#include "c8/private/instruction.h"
#include "c8/private/symbol.h"

#include "unity.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define BYTECODE_SIZE (C8_MEMSIZE - C8_PROG_START)
#define BUF_SIZE      (BYTECODE_SIZE * 100)

char          buf[BUF_SIZE];
uint8_t*      bytecode;
int           fmtCount;
int           insCount;

C8_SymbolList symbols;
C8_LabelList  labels;

extern int    c8_initialize_labels(C8_LabelList*);
extern int    c8_initialize_symbols(C8_SymbolList*);
extern int    c8_line_count(const char*);
extern int    c8_parse_line(char*, int, C8_SymbolList*, const C8_LabelList*);
extern int    c8_parse_word(char*, const char*, int, C8_Symbol*, const C8_LabelList*);
extern void   c8_put16(uint8_t*, uint16_t, int);
extern void   c8_split_lines(char**, char*);
extern int    c8_tokenize(char**, char*, const char*, int);
extern int    c8_to_upper(char*);
extern int    c8_write(uint8_t*, size_t, C8_SymbolList*, const C8_Source*);

void          setUp(void) {
    bytecode     = calloc(BYTECODE_SIZE, 1);
    symbols.s    = calloc(C8_SYMBOL_CEILING, sizeof(C8_Symbol));
    symbols.ceil = C8_SYMBOL_CEILING;
    labels.l     = calloc(C8_LABEL_CEILING, sizeof(C8_Label));
    labels.ceil  = C8_LABEL_CEILING;

    for (fmtCount = 0; c8_formats[fmtCount].cmd != C8_I_NULL; fmtCount++)
        ;
    for (insCount = 0; c8_instructionStrings[insCount] != NULL; insCount++)
        ;

    memset(bytecode, 0, BYTECODE_SIZE);
    memset(buf, 0, BUF_SIZE);

    memset(labels.l, 0, C8_LABEL_CEILING * sizeof(C8_Label));
    labels.len  = 0;
    labels.ceil = C8_LABEL_CEILING;

    memset(symbols.s, 0, C8_SYMBOL_CEILING * sizeof(C8_Symbol));
    symbols.len  = 0;
    symbols.ceil = C8_SYMBOL_CEILING;
}

void tearDown(void) {
    free(bytecode);
    free(symbols.s);
    free(labels.l);
}

void test_c8_encode_WithEmptyInput(void) {
    int result = c8_encode("", bytecode, BYTECODE_SIZE, C8_ARG_VERBOSE);
    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, result);
}

void test_c8_encode_WithValidInput(void) {
    int result = c8_encode("ADD V0, x12\n", bytecode, BYTECODE_SIZE, C8_ARG_VERBOSE);
    TEST_ASSERT_EQUAL_INT(2, result);
    TEST_ASSERT_EQUAL_INT(0x70, bytecode[0]);
    TEST_ASSERT_EQUAL_INT(0x12, bytecode[1]);
}

void test_c8_encode_WithInvalidInput(void) {
    int result = c8_encode("ADD V0, x123456\n", bytecode, BYTECODE_SIZE, C8_ARG_VERBOSE);
    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, result);
}

/* Assemble s and compare the result with the expected bytecode */
static void assert_encodes(const char* s, const uint8_t* expected, int len) {
    TEST_ASSERT_EQUAL_INT_MESSAGE(len, c8_encode(s, bytecode, BYTECODE_SIZE, 0), s);
    TEST_ASSERT_EQUAL_HEX8_ARRAY_MESSAGE(expected, bytecode, len, s);
}

#define ASSERT_ENCODES(s, ...)                                                                     \
    {                                                                                              \
        const uint8_t expected[] = { __VA_ARGS__ };                                                \
        assert_encodes(s, expected, sizeof(expected));                                             \
    }

#define ASSERT_SYNTAX_ERROR(s)                                                                     \
    TEST_ASSERT_EQUAL_INT_MESSAGE(C8_SYNTAX_ERROR_EXCEPTION,                                       \
                                  c8_encode(s, bytecode, BYTECODE_SIZE, 0),                        \
                                  s)

void test_c8_encode_WithInvalidSymbol(void) {
    ASSERT_SYNTAX_ERROR("BOGUS V0\n");
    ASSERT_SYNTAX_ERROR("JP nowhere\n");
    ASSERT_SYNTAX_ERROR("LD V0, \xFF\n");
}

void test_c8_encode_WhereInputHasNoTrailingNewline(void) { ASSERT_ENCODES("CLS", 0x00, 0xE0); }

void test_c8_encode_WhereInputHasBlankLines(void) {
    ASSERT_ENCODES("CLS\r\n\r\nRET\r\n", 0x00, 0xE0, 0x00, 0xEE);
    ASSERT_ENCODES("CLS\n \nRET\n", 0x00, 0xE0, 0x00, 0xEE);
    ASSERT_ENCODES("\n; comment\n\t; comment\nCLS\n\n", 0x00, 0xE0);
}

void test_c8_encode_WhereErrorIsAfterBlankLines(void) {
    ASSERT_SYNTAX_ERROR("CLS\n\n\nJP nowhere\n");
    TEST_ASSERT_EQUAL_STRING("Line 4: Invalid symbol 'NOWHERE'", c8_exception);
    ASSERT_SYNTAX_ERROR("loop:\n\nLoop:");
    TEST_ASSERT_EQUAL_STRING("Duplicate label definition.\nLine 3: Loop:", c8_exception);
    ASSERT_SYNTAX_ERROR("CLS\n\nLD V0, V1, V2 ; bad\n");
    TEST_ASSERT_EQUAL_STRING("Line 3: LD V0, V1, V2 ; bad", c8_exception);
}

void test_c8_encode_WhereLabelIsForwardReference(void) {
    ASSERT_ENCODES("JP main\ndata: .DB 1\nmain:\nLD I, data\n", 0x12, 0x03, 0x01, 0xA2, 0x02);
}

void test_c8_encode_WhereLabelLooksLikeInt(void) {
    ASSERT_ENCODES("XLOOP: JP XLOOP\n", 0x12, 0x00);
    ASSERT_ENCODES("CLS\nxfade: JP XFADE\n", 0x00, 0xE0, 0x12, 0x02);
    // Not a label
    ASSERT_ENCODES("JP xfad\n", 0x1F, 0xAD);
}

void test_c8_encode_WhereLabelLooksLikeRegister(void) {
    ASSERT_ENCODES("CALL VEL\nVEL: RET\n", 0x22, 0x02, 0x00, 0xEE);
    ASSERT_SYNTAX_ERROR("VE: RET\n");
}

void test_c8_encode_WhereLabelIsInstruction(void) { ASSERT_SYNTAX_ERROR("exit:\nJP exit\n"); }

void test_c8_encode_WhereLabelIsNotAtStartOfLine(void) { ASSERT_SYNTAX_ERROR("CLS loop:\n"); }

void test_c8_encode_WhereInputHasManyLabels(void) {
    int len   = 0;
    int count = C8_LABEL_CEILING * 3;
    for (int i = 0; i < count; i++) {
        len += sprintf(buf + len, "label%d: JP label%d\n", i, count - 1 - i);
    }
    TEST_ASSERT_EQUAL_INT(count * 2, c8_encode(buf, bytecode, BYTECODE_SIZE, 0));
    for (int i = 0; i < count; i++) {
        int addr = C8_PROG_START + (count - 1 - i) * 2;
        TEST_ASSERT_EQUAL_HEX16(0x1000 | addr, bytecode[i * 2] << 8 | bytecode[i * 2 + 1]);
    }
}

void test_c8_encode_WithInvalidOperands(void) {
    const char* invalid[] = {
        "LD V1, 12abc",
        "LD VZ, 1",
        "LD V10, 1",
        "JP V5, 0x300",
        "LD V1, -1",
        "LD V1, 256",
        "JP 0x1000",
        "LD V0, 4294967297",
        "CLS 1",
        "LD V0, 1, 256",
        "LD V0, 1, 0x1234",
        "DRW V0, V1, 1, 2, 3",
        "5",
        "V0",
        "foo: 5",
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        ASSERT_SYNTAX_ERROR(invalid[i]);
    }
}

void test_c8_encode_WhereDelimitersVary(void) {
    ASSERT_ENCODES("LD\tV0, 1\n", 0x60, 0x01);
    ASSERT_ENCODES("DRW V0,V1,2\n", 0xD0, 0x12);
    ASSERT_ENCODES("DRW V0 V1 2\n", 0xD0, 0x12);
    ASSERT_ENCODES("CLS;clear\n", 0x00, 0xE0);
    ASSERT_ENCODES("JP V0, 0x300\n", 0xB3, 0x00);
}

void test_c8_encode_WhereDataHasMultipleValues(void) {
    ASSERT_ENCODES(".DB 1, 2, 3\n", 0x01, 0x02, 0x03);
    ASSERT_ENCODES(".db 0xFF\n", 0xFF);
    ASSERT_ENCODES(".DW 0x1234 0x5678\n", 0x12, 0x34, 0x56, 0x78);
}

void test_c8_encode_WithInvalidData(void) {
    const char* invalid[] = { ".DB",       ".DW",     ".DB 256",    ".DB 0x10001", ".DB 1, foo",
                              ".DW 65536", ".DW foo", ".DB 1, CLS", ".DB -1",      ".DB \"a\"" };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        ASSERT_SYNTAX_ERROR(invalid[i]);
    }
}

void test_c8_encode_WhereLineHasTooManyWords(void) {
    int len = sprintf(buf, ".DB");
    for (int i = 1; i < C8_ENCODE_MAX_WORDS; i++) {
        len += sprintf(buf + len, " %d", i);
    }
    TEST_ASSERT_EQUAL_INT(C8_ENCODE_MAX_WORDS - 1, c8_encode(buf, bytecode, BYTECODE_SIZE, 0));

    sprintf(buf + len, " 0");
    ASSERT_SYNTAX_ERROR(buf);
}

void test_c8_encode_WithString(void) {
    ASSERT_ENCODES(".ds \"a  B\"", 'a', ' ', ' ', 'B');
    ASSERT_ENCODES(".DS \"a ;b, c\" ; comment", 'a', ' ', ';', 'b', ',', ' ', 'c');
    ASSERT_ENCODES("msg: .DS \" a: \"\nLD I, msg", ' ', 'a', ':', ' ', 0xA2, 0x00);
}

void test_c8_encode_WithInvalidString(void) {
    const char* invalid[] = { ".DS",         ".DS abc",     ".DS \"abc", ".DS \"abc ; comment",
                              ".DS \"a\" b", ".DS b \"a\"", "\"a\"",     "CLS \"a\"" };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        ASSERT_SYNTAX_ERROR(invalid[i]);
    }
}

void test_c8_encode_WhereOutputIsFull(void) {
    // Exactly fits
    int len = 0;
    for (int i = 0; i < BYTECODE_SIZE - 1; i++) {
        len += sprintf(buf + len, ".DB 1\n");
    }
    sprintf(buf + len, ".DB 2");
    TEST_ASSERT_EQUAL_INT(BYTECODE_SIZE, c8_encode(buf, bytecode, BYTECODE_SIZE, 0));
    TEST_ASSERT_EQUAL_INT(2, bytecode[BYTECODE_SIZE - 1]);

    // A larger buffer does not allow a larger program
    sprintf(buf + len, ".DW 2");
    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION,
                          c8_encode(buf, bytecode, BYTECODE_SIZE * 2, 0));
}

void test_c8_encode_WhereOutputIsTooSmall(void) {
    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, c8_encode(".DB 1\nCLS\n", bytecode, 2, 0));
    TEST_ASSERT_EQUAL_INT(0, bytecode[2]);
}

void test_c8_remove_comment_WhereCommentHasNoLeadingWhitespace(void) {
    sprintf(buf, "CLS;comment");
    TEST_ASSERT_EQUAL_STRING("CLS", c8_remove_comment(buf));
}

void test_c8_remove_comment_WhereSemicolonIsInString(void) {
    sprintf(buf, ".DS \"a ;b\" ; comment");
    TEST_ASSERT_EQUAL_STRING(".DS \"a ;b\"", c8_remove_comment(buf));
}

void test_c8_remove_comment_WhereStringHasNoComment(void) {
    const char* s = "String without a comment";
    sprintf(buf, "%s", s);
    TEST_ASSERT_EQUAL_STRING(s, c8_remove_comment(buf));
}

void test_c8_remove_comment_WhereStringHasCommentAtEnd(void) {
    const char* s = "String with a comment";
    sprintf(buf, "%s ; comment", s);
    TEST_ASSERT_EQUAL_STRING(s, c8_remove_comment(buf));
}

void test_c8_remove_comment_WhereStringIsOnlyComment(void) {
    const char* s = "; A comment";
    sprintf(buf, "%s", s);
    TEST_ASSERT_EQUAL_INT(0, strlen(c8_remove_comment(buf)));
}

void test_c8_encode_WhereStringIsOnlyComment(void) {
    const char* s = "; A comment";
    sprintf(buf, "%s\n", s);
    int r = c8_encode(buf, bytecode, BYTECODE_SIZE, 0);
    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, r);
    TEST_ASSERT_EQUAL_INT(0, bytecode[0]);
}

void test_c8_initialize_labels(void) {
    free(labels.l);
    TEST_ASSERT_EQUAL_INT(0, c8_initialize_labels(&labels));
    TEST_ASSERT_EQUAL_INT(0, labels.len);
    TEST_ASSERT_EQUAL_INT(C8_LABEL_CEILING, labels.ceil);
}

void test_c8_initialize_symbols(void) {
    free(symbols.s);
    TEST_ASSERT_EQUAL_INT(0, c8_initialize_symbols(&symbols));
    TEST_ASSERT_EQUAL_INT(0, symbols.len);
    TEST_ASSERT_EQUAL_INT(C8_SYMBOL_CEILING, symbols.ceil);
}

void test_c8_line_count_WhereStringHasOneLine(void) {
    const char* s = "ABCD";
    sprintf(buf, "%s", s);
    TEST_ASSERT_EQUAL_INT(1, c8_line_count(s));
}

void test_c8_line_count_WhereStringHasMultipleLines(void) {
    const char* s = "ABCD\nEFGH\nIJKL\n";
    sprintf(buf, "%s", s);
    TEST_ASSERT_EQUAL_INT(4, c8_line_count(buf));
}

void test_c8_parse_line_WhereLineIsEmpty(void) {
    const char* s = "";
    sprintf(buf, "%s", s);
    TEST_ASSERT_EQUAL_INT(0, c8_parse_line(buf, 1, &symbols, &labels));
}

void test_c8_parse_line_WhereLineContainsWhitespace(void) {
    const char* s = "  ";
    sprintf(buf, "%s", s);
    TEST_ASSERT_EQUAL_INT(0, c8_parse_line(buf, 1, &symbols, &labels));
}

void test_c8_parse_line_WhereLineContainsInstruction(void) {
    const char* s = "JP V0, $321";
    sprintf(buf, "%s", s);
    TEST_ASSERT_EQUAL_INT(0, c8_parse_line(buf, 1, &symbols, &labels));
}

void test_c8_parse_line_WhereLineContainsDS(void) {
    const char* s = "Hello world";
    sprintf(buf, ".DS \"%s\"", s);

    int ret = c8_parse_line(buf, 1, &symbols, &labels);

    TEST_ASSERT_EQUAL_INT(0, ret);
    for (int i = 0; s[i] != '\0'; i++) {
        TEST_ASSERT_EQUAL_INT(C8_SYM_DB, symbols.s[i].type);
        TEST_ASSERT_EQUAL_INT((uint8_t) s[i], symbols.s[i].value);
        TEST_ASSERT_EQUAL_INT(1, symbols.s[i].ln);
    }
}

void test_c8_parse_word_WhereWordIsLabelDefinition(void) {
    const char* s = "ldef";

    sprintf(buf, "%s:", s);
    labels.len = 1;
    sprintf(labels.l[0].identifier, "%s", s);
    int r = c8_parse_word(buf, NULL, 1, &symbols.s[0], &labels);

    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_LABEL_DEFINITION, symbols.s[0].type);
    TEST_ASSERT_EQUAL_INT(0, symbols.s[0].value);
}

void test_c8_parse_word_WhereWordIsInstruction(void) {
    int ins = 0;

    sprintf(buf, "%s", c8_instructionStrings[ins]);
    int r = c8_parse_word(buf, NULL, 1, &symbols.s[0], &labels);

    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_INSTRUCTION, symbols.s[0].type);
    TEST_ASSERT_EQUAL_INT(ins, symbols.s[0].value);
}

void test_c8_parse_word_WhereWordIsDB(void) {
    int v = 100;
    sprintf(buf, "%s", C8_S_DB);
    sprintf(buf + 10, "%d", v);
    int r = c8_parse_word(buf, buf + 10, 1, &symbols.s[0], &labels);

    TEST_ASSERT_EQUAL_INT(1, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_DB, symbols.s[0].type);
    TEST_ASSERT_EQUAL_INT(v, symbols.s[0].value);
}

void test_c8_parse_word_WhereWordIsDW(void) {
    int v = 500;
    sprintf(buf, "%s", C8_S_DW);
    sprintf(buf + 10, "%d", v);
    int r = c8_parse_word(buf, buf + 10, 1, &symbols.s[0], &labels);

    TEST_ASSERT_EQUAL_INT(1, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_DW, symbols.s[0].type);
    TEST_ASSERT_EQUAL_INT(v, symbols.s[0].value);
}

void test_c8_parse_word_WhereWordIsRegister(void) {
    int v = 12;
    sprintf(buf, "V%01x", v);
    int r = c8_parse_word(buf, NULL, 1, &symbols.s[0], &labels);

    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_V, symbols.s[0].type);
    TEST_ASSERT_EQUAL_INT(v, symbols.s[0].value);
}

void test_c8_parse_word_WhereWordIsReservedIdentifier(void) {
    sprintf(buf, "%s", C8_S_HF);
    int r = c8_parse_word(buf, NULL, 1, &symbols.s[0], &labels);

    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_HF, symbols.s[0].type);
    TEST_ASSERT_EQUAL_INT(0, symbols.s[0].value);

    sprintf(buf, "%s", C8_S_IP);
    r = c8_parse_word(buf, NULL, 1, &symbols.s[0], &labels);

    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_IP, symbols.s[0].type);
    TEST_ASSERT_EQUAL_INT(0, symbols.s[0].value);
}

void test_c8_parse_word_WhereWordIsInt(void) {
    int v4  = 8;
    int v8  = 128;
    int v12 = 512;

    sprintf(buf, "$%x", v4);
    int r = c8_parse_word(buf, NULL, 1, &symbols.s[0], &labels);
    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_INT4, symbols.s[0].type);
    TEST_ASSERT_EQUAL_INT(v4, symbols.s[0].value);

    memset(buf, 0, BUF_SIZE);

    sprintf(buf, "$%x", v8);
    r = c8_parse_word(buf, NULL, 1, &symbols.s[0], &labels);
    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_INT8, symbols.s[0].type);
    TEST_ASSERT_EQUAL_INT(v8, symbols.s[0].value);

    memset(buf, 0, BUF_SIZE);

    sprintf(buf, "$%x", v12);
    r = c8_parse_word(buf, NULL, 1, &symbols.s[0], &labels);
    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_INT12, symbols.s[0].type);
    TEST_ASSERT_EQUAL_INT(v12, symbols.s[0].value);
}

void test_c8_parse_word_WhereWordIsLabel(void) {
    const char* l = "LABEL";
    labels.len    = 2;
    sprintf(labels.l[0].identifier, "otherlabel");
    sprintf(labels.l[1].identifier, "%s", l);
    sprintf(buf, "%s", l);

    int r = c8_parse_word(buf, NULL, 1, &symbols.s[0], &labels);
    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_LABEL, symbols.s[0].type);
    TEST_ASSERT_EQUAL_INT(1, symbols.s[0].value);
}

void test_c8_parse_word_WhereWordIsInvalid(void) {
    const char* s = "Invalid";
    sprintf(buf, "%s", s);

    int r = c8_parse_word(buf, NULL, 1, &symbols.s[0], &labels);
    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, r);
    TEST_ASSERT_EQUAL_INT(0, symbols.len);
}

void test_c8_put16(void) {
    c8_put16(bytecode, 0xABCD, 0);
    TEST_ASSERT_EQUAL_INT(0xAB, bytecode[0]);
    TEST_ASSERT_EQUAL_INT(0xCD, bytecode[1]);
}

void test_c8_tokenize_WhereStringIsOnlyWhitespace(void) {
    sprintf(buf, "\t\t      ");
    char* s[64];
    TEST_ASSERT_EQUAL_INT(1, c8_tokenize(s, buf, " ", 10));
}

void test_c8_tokenize_WhereStringContainsMultipleWords(void) {
    sprintf(buf, "hello, world!");
    char* s[64];
    TEST_ASSERT_EQUAL_INT(2, c8_tokenize(s, buf, " ", 10));
    TEST_ASSERT_EQUAL_STRING("hello,", s[0]);
    TEST_ASSERT_EQUAL_STRING("world!", s[1]);
}

void test_c8_tokenize_WithWordDelimiters(void) {
    sprintf(buf, "\tDRW V0,V1 ,\t1\r");
    char* s[64];
    TEST_ASSERT_EQUAL_INT(4, c8_tokenize(s, buf, C8_WORD_DELIMITERS, 10));
    TEST_ASSERT_EQUAL_STRING("DRW", s[0]);
    TEST_ASSERT_EQUAL_STRING("V0", s[1]);
    TEST_ASSERT_EQUAL_STRING("V1", s[2]);
    TEST_ASSERT_EQUAL_STRING("1", s[3]);
}

void test_c8_split_lines_WhereStringHasBlankLines(void) {
    sprintf(buf, "CLS\n\n \nRET\n");
    char* s[5];
    c8_split_lines(s, buf);
    TEST_ASSERT_EQUAL_STRING("CLS", s[0]);
    TEST_ASSERT_EQUAL_STRING("", s[1]);
    TEST_ASSERT_EQUAL_STRING(" ", s[2]);
    TEST_ASSERT_EQUAL_STRING("RET", s[3]);
    TEST_ASSERT_EQUAL_STRING("", s[4]);
}

void test_c8_to_upper(void) {
    sprintf(buf, "hello, world!");
    c8_to_upper(buf);
    TEST_ASSERT_EQUAL_STRING("HELLO, WORLD!", buf);
}

void test_c8_write(void) {
    const C8_Source source = { NULL, NULL, 0 };

    for (int i = 0; i < 64; i++) {
        switch (i % 3) {
        case 0:
            symbols.s[i].type  = C8_SYM_INSTRUCTION;
            symbols.s[i].value = C8_I_RET;
            break;
        case 1:
            symbols.s[i].type  = C8_SYM_DB;
            symbols.s[i].value = 16;
            break;
        case 2:
            symbols.s[i].type  = C8_SYM_DW;
            symbols.s[i].value = 512;
            break;
        }
    }
    TEST_ASSERT_EQUAL_INT(0, c8_write(bytecode, BYTECODE_SIZE, &symbols, &source));

    int i           = 0;
    int bytecodeIdx = 0;
    while (i < symbols.len) {
        switch (symbols.s[i].type) {
        case C8_SYM_INSTRUCTION:
            TEST_ASSERT_EQUAL_INT(C8_I_RET, bytecode[bytecodeIdx++]);
            break;
        case C8_SYM_DB:
            TEST_ASSERT_EQUAL_INT(16, bytecode[bytecodeIdx++]);
            break;
        case C8_SYM_DW:
            TEST_ASSERT_EQUAL_INT(512, bytecode[bytecodeIdx]);
            bytecodeIdx += 2;
            break;
        default:
            break;
        }
        i++;
    }
}

void test_c8_write_WhereProgramIsTooLarge(void) {
    const C8_Source source = { NULL, NULL, 0 };

    symbols.len            = 4096;
    symbols.ceil           = 4096;
    free(symbols.s);
    symbols.s = malloc(sizeof(C8_Symbol) * 4096);
    for (int i = 0; i < 4096; i++) {
        switch (i % 3) {
        case 0:
            symbols.s[i].type  = C8_SYM_INSTRUCTION;
            symbols.s[i].value = C8_I_RET;
            break;
        case 1:
            symbols.s[i].type  = C8_SYM_DB;
            symbols.s[i].value = 16;
            break;
        case 2:
            symbols.s[i].type  = C8_SYM_DW;
            symbols.s[i].value = 512;
            break;
        }
    }

    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION,
                          c8_write(bytecode, BYTECODE_SIZE, &symbols, &source));
}

void test_c8_encode_WhereLineIsLong(void) {
    char text[301];
    memset(text, 'A', sizeof(text) - 1);
    text[sizeof(text) - 1] = '\0';
    snprintf(buf, BUF_SIZE, ".DS \"%s\"\n", text);

    TEST_ASSERT_EQUAL_INT(300, c8_encode(buf, bytecode, BYTECODE_SIZE, 0));
    TEST_ASSERT_EQUAL_MEMORY(text, bytecode, 300);
}

void test_c8_encode_WhereProgramHasManyLines(void) {
    for (int i = 0; i < BYTECODE_SIZE / 2; i++) {
        strcpy(&buf[i * 4], "CLS\n");
    }

    TEST_ASSERT_EQUAL_INT(BYTECODE_SIZE, c8_encode(buf, bytecode, BYTECODE_SIZE, 0));
}
