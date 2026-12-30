#include "c8/private/exception.h"

#include "unity.h"

#include "util.c"

void setUp(void) {}
void tearDown(void) {}

void test_c8_handle_exception(void) {
    sprintf(c8_exception, "Hello");
    REDIRECT_STDERR;
    c8_handle_exception(C8_AUDIO_EXCEPTION);
    RESTORE_STDERR;
    const char* expected = "libc8: An error occurred while playing audio.\nlibc8: Hello\n";
    TEST_ASSERT_EQUAL_STRING(expected, stdio_buffer);
}

static int  hook_calls;

static void hook(void) { hook_calls++; }

void        test_c8_handle_exception_WithHook(void) {
    REDIRECT_STDERR;
    c8_exceptionHook = hook;
    c8_handle_exception(C8_AUDIO_EXCEPTION);
    c8_exceptionHook = NULL;
    c8_handle_exception(C8_AUDIO_EXCEPTION);
    RESTORE_STDERR;
    TEST_ASSERT_EQUAL_INT(1, hook_calls);
}
