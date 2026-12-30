/**
 * @file c8/private/util.c
 * @note NOT EXPORTED
 *
 * Miscellaneous useful functions.
 */

#include "util.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Get the integer value of hexadecimal ASCII representation
 *
 * @param c the char to convert
 *
 * @return -1 if failed, otherwise 0-15
 */
int c8_hex_to_int(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

/**
 * @brief Parse decimal or hexadecimal integer from `s`
 *
 * Converts string `s` to an integer. Assumes decimal unless the first
 * character is `'$'` or `'x'`, or the string starts with `0x` (hexadecimal) or
 * `0b` (binary).
 *
 * The entire string must be a valid non-negative integer that fits in an `int`.
 * Whitespace around it is ignored.
 *
 * @param s The string to convert.
 *
 * @return -1 if failed, otherwise whatever the value is
 */
int c8_parse_int(const char* s) {
    while (isspace((unsigned char) *s)) {
        s++;
    }

    int  base = 10;
    char c    = toupper((unsigned char) s[0]);
    if (c == '$' || c == 'X') {
        base = 16;
        s += 1;
    } else if (c == '0' && toupper((unsigned char) s[1]) == 'X') {
        base = 16;
        s += 2;
    } else if (c == '0' && toupper((unsigned char) s[1]) == 'B') {
        base = 2;
        s += 2;
    }

    // strtoll would also accept a sign, more whitespace, or another prefix here
    c = toupper((unsigned char) s[0]);
    if (!isxdigit((unsigned char) c)
        || (c == '0' && base == 16 && toupper((unsigned char) s[1]) == 'X')) {
        return -1;
    }

    char* endptr     = NULL;
    errno            = 0;
    long long result = strtoll(s, &endptr, base);
    if (s == endptr || errno || result > INT_MAX) {
        return -1;
    }

    while (isspace((unsigned char) *endptr)) {
        endptr++;
    }

    return *endptr == '\0' ? (int) result : -1;
}

/**
 * @brief Convert all characters in null-terminated string s to uppercase
 *
 * @param s string to convert
 */
int c8_to_upper(char* s) {
    while (*s) {
        *s = toupper((unsigned char) *s);
        s++;
    }
    return 1;
}

/**
 * @brief Trim leading and trailing whitespace from `s`
 *
 * Puts a `NULL` character after the last non-whitespace character and
 * returns a pointer to the first non-whitespace character.
 *
 * @param s string to trim
 * @return pointer to first non-whitespace character after `s`.
 */
char* c8_trim(char* s) {
    if (s == NULL) {
        return NULL;
    }

    int len      = strlen(s);
    int startIdx = 0;
    int endIdx   = len - 1;

    while (startIdx < len && isspace((unsigned char) s[startIdx])) {
        startIdx++;
    }

    if (startIdx == len) {
        return &s[len]; // empty string
    }
    while (endIdx > 0 && isspace((unsigned char) s[endIdx])) {
        endIdx--;
    }

    if (endIdx < len) {
        s[endIdx + 1] = '\0';
    }
    return &s[startIdx];
}
