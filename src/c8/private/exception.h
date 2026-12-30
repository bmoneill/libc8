/**
 * @file c8/private/exception.h
 * @note NOT EXPORTED
 *
 * Stuff for handling exceptions.
 */

#ifndef C8_EXCEPTION_H
#define C8_EXCEPTION_H

#include "../error.h"

#include <stdio.h>

/**
 * @brief Maximum size of exception message
 */
#define C8_EXCEPTION_MESSAGE_SIZE BUFSIZ

/**
 * @brief Exception handling macro
 */
#define C8_EXCEPTION(code, ...)                                                                    \
    {                                                                                              \
        snprintf(c8_exception, C8_EXCEPTION_MESSAGE_SIZE, __VA_ARGS__);                            \
        c8_handle_exception(code);                                                                 \
    }

/**
 * @brief Message to print when calling `c8_handle_exception` with a non-zero code
 */
extern char c8_exception[C8_EXCEPTION_MESSAGE_SIZE];

void        c8_handle_exception(C8_ExceptionCode);

#endif
