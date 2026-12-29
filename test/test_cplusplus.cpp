// The public headers must compile as C++ and declare everything with C linkage.
// Redeclaring a function or variable that a header left with C++ linkage is an error.
#include "c8/chip8.h"
#include "c8/common.h"
#include "c8/decode.h"
#include "c8/encode.h"
#include "c8/error.h"
#include "c8/font.h"
#include "c8/graphics.h"

extern "C" {
void               c8_decode(FILE*, FILE*, int);
char*              c8_remove_comment(char*);
int                c8_render(C8_Display*, int*);
void               c8_set_fonts(C8*, C8_SmallFont, C8_BigFont);
int                c8_validate(const C8*);
extern const char* c8_fontNames[2][5];
extern int         c8_lineCount;
}

static_assert(C8_IO_EXCEPTION < 0, "error codes must be public and negative");
