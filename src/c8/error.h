/**
 * @file c8/error.h
 *
 * Error codes returned by libc8 functions.
 *
 * Unless noted otherwise, functions that return an `int` status return 0 on
 * success and one of the (negative) codes below on failure. `c8_encode` returns
 * the length of the resulting bytecode on success, and `c8_tick` returns -1, -2,
 * or a key index (see c8/graphics.h).
 */

#ifndef C8_ERROR_H
#define C8_ERROR_H

/**
 * @brief Exception code enum
 */
typedef enum {
    C8_SYNTAX_ERROR_EXCEPTION      = -3, //!< Invalid assembly code or instruction
    C8_STACK_OVERFLOW_EXCEPTION    = -4, //!< `CALL` with a full stack
    C8_STACK_UNDERFLOW_EXCEPTION   = -5, //!< `RET` with an empty stack
    C8_IO_EXCEPTION                = -6, //!< A file could not be opened, read, or written
    C8_INVALID_STATE_EXCEPTION     = -7, //!< The `C8` is in an invalid state (see `c8_validate`)
    C8_INVALID_PARAMETER_EXCEPTION = -8, //!< Invalid palette, quirk, or font, or ROM too big
    C8_GRAPHICS_EXCEPTION          = -9, //!< Graphics backend failure
    C8_AUDIO_EXCEPTION             = -10, //!< Audio backend failure
} C8_ExceptionCode;

#endif
