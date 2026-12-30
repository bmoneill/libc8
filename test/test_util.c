#include "c8/private/util.h"
#include "unity.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define BUF_SIZE 64

char buf[BUF_SIZE];

void setUp(void) {
    srand(time(NULL));
    memset(buf, 0, BUF_SIZE);
}

void tearDown(void) {}

void test_c8_hex_to_int_WhereStringIsLowercase(void) {
    int  n = (rand() % 6) + 10;
    char c = (n + 0x61) - 10;
    TEST_ASSERT_EQUAL_INT(n, c8_hex_to_int(c));
}

void test_c8_hex_to_int_WhereStringIsUppercase(void) {
    int  n = (rand() % 6) + 10;
    char c = (n + 0x41) - 10;
    TEST_ASSERT_EQUAL_INT(n, c8_hex_to_int(c));
}

void test_c8_hex_to_int_WhereStringIsDecimal(void) {
    int  n = rand() % 10;
    char c = n + 0x30;
    TEST_ASSERT_EQUAL_INT(n, c8_hex_to_int(c));
}

void test_c8_parse_int_WhereStringIsDecimal(void) {
    int n = rand();
    sprintf(buf, "%d", n);
    TEST_ASSERT_EQUAL_INT(n, c8_parse_int(buf));
}

void test_c8_parse_int_WhereStringIsHexWithDollarPrefix(void) {
    int n = rand();
    sprintf(buf, "$%x", n);
    TEST_ASSERT_EQUAL_INT(n, c8_parse_int(buf));
}

void test_c8_parse_int_WhereStringIsHexWithXPrefix(void) {
    int n = rand();
    sprintf(buf, "x%x", n);
    TEST_ASSERT_EQUAL_INT(n, c8_parse_int(buf));
}

void test_c8_parse_int_WhereStringIsHexWithVPrefix(void) {
    sprintf(buf, "V1");
    TEST_ASSERT_EQUAL_INT(-1, c8_parse_int(buf));
}

void test_c8_parse_int_WhereStringIsBinary(void) {
    sprintf(buf, "0b1010");
    TEST_ASSERT_EQUAL_INT(10, c8_parse_int(buf));
}

void test_c8_parse_int_WhereStringIsPartiallyInt(void) {
    const char* invalid[] = { "12abc", "$12G", "x1Z", "0b12",   "1 2",   "$",     "x",
                              "0x",    "0b",   "0b2", "0x0x12", "$0x12", "x0X12", "0b0b1" };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); i++) {
        TEST_ASSERT_EQUAL_INT_MESSAGE(-1, c8_parse_int(invalid[i]), invalid[i]);
    }
}

void test_c8_parse_int_WhereHexStartsWithZero(void) {
    TEST_ASSERT_EQUAL_INT(0x12, c8_parse_int("0x012"));
    TEST_ASSERT_EQUAL_INT(0xB1, c8_parse_int("$0B1"));
}

void test_c8_parse_int_WhereIntHasSign(void) {
    TEST_ASSERT_EQUAL_INT(-1, c8_parse_int("-5"));
    TEST_ASSERT_EQUAL_INT(-1, c8_parse_int("+5"));
    TEST_ASSERT_EQUAL_INT(-1, c8_parse_int("$-5"));
}

void test_c8_parse_int_WhereIntOverflows(void) {
    TEST_ASSERT_EQUAL_INT(INT_MAX, c8_parse_int("$7FFFFFFF"));
    TEST_ASSERT_EQUAL_INT(-1, c8_parse_int("$80000000"));
    TEST_ASSERT_EQUAL_INT(-1, c8_parse_int("4294967297"));
    TEST_ASSERT_EQUAL_INT(-1, c8_parse_int("99999999999999999999999"));
}

void test_c8_parse_int_WhereStringHasSurroundingWhitespace(void) {
    TEST_ASSERT_EQUAL_INT(0x12, c8_parse_int(" 0x12\r\n"));
}

void test_c8_parse_int_WhereStringIsEmpty(void) { TEST_ASSERT_EQUAL_INT(-1, c8_parse_int(buf)); }

void test_c8_parse_int_WhereIntIsZero(void) {
    int n = 0;
    sprintf(buf, "%d", n);
    TEST_ASSERT_EQUAL_INT(n, c8_parse_int(buf));
}

void test_c8_parse_int_WhereStringDoesNotContainInt(void) {
    sprintf(buf, "A string without an integer");
    TEST_ASSERT_EQUAL_INT(-1, c8_parse_int(buf));
}

void test_c8_trim_WhereStringIsOnlyWhitespace(void) {
    sprintf(buf, "      \t\t");
    TEST_ASSERT_EQUAL_INT(0, strlen(c8_trim(buf)));

    // Nothing after the end of the string should be returned
    memcpy(buf, " \0next", 7);
    TEST_ASSERT_EQUAL_PTR(buf + 1, c8_trim(buf));
}

void test_c8_trim_WhereStringHasLeadingWhitespace(void) {
    const char* content = "Hello there";
    sprintf(buf, "        \t\t  %s", content);
    TEST_ASSERT_EQUAL_STRING(content, c8_trim(buf));
}

void test_c8_trim_WhereStringHasTrailingWhitespace(void) {
    const char* content = "Hello there";
    sprintf(buf, "%s        \t\t\t", content);
    TEST_ASSERT_EQUAL_STRING(content, c8_trim(buf));
}

void test_c8_trim_leading_WhereStringHasLeadingAndTrailingWhitespace(void) {
    const char* content = "Hello there";
    sprintf(buf, "         \t\t       %s   \t\t\t", content);
    TEST_ASSERT_EQUAL_STRING(content, c8_trim(buf));
}

void test_c8_trim_WhereStringHasNoWhitespace(void) {
    const char* content = "Hello there";
    sprintf(buf, "%s", content);
    TEST_ASSERT_EQUAL_STRING(content, c8_trim(buf));
}
