/**
 * @file c8/encode.h
 *
 * Base assembler code
 */

#ifndef C8_PARSE_H
#define C8_PARSE_H

#include "error.h"

#include <stddef.h>
#include <stdint.h>

/**
 * @brief Print verbose output
 */
#define C8_ARG_VERBOSE 1

/**
 * @brief Maximum number of words per line
 */
#define C8_ENCODE_MAX_WORDS 100

#ifdef __cplusplus
extern "C" {
#endif

int   c8_encode(const char*, uint8_t*, size_t, int);
char* c8_remove_comment(char*);

#ifdef __cplusplus
}
#endif

#endif
