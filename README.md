<div align="center">
    <h1><b>libc8</b></h1>
    <h4>
        A C library and TUI toolkit for interpreting, assembling, and disassembling
        CHIP-8 and SCHIP code.
    </h4>
    <a href="https://github.com/bmoneill/libc8/actions/workflows/ci-linux.yml"><img src="https://github.com/bmoneill/libc8/actions/workflows/ci-linux.yml/badge.svg?branch=main" alt="Linux CI status" /></a>
    <a href="https://github.com/bmoneill/libc8/actions/workflows/ci-macos.yml"><img src="https://github.com/bmoneill/libc8/actions/workflows/ci-macos.yml/badge.svg?branch=main" alt="macOS CI status" /></a>
    <a href="https://github.com/bmoneill/libc8/actions/workflows/ci-windows.yml"><img src="https://github.com/bmoneill/libc8/actions/workflows/ci-windows.yml/badge.svg?branch=main" alt="Windows CI status" /></a>
    <a href="https://bmoneill.github.io/libc8"><img src="https://github.com/bmoneill/libc8/actions/workflows/doxygen.yml/badge.svg?branch=main" alt="Doxygen Status"></a>
    <a href="https://github.com/bmoneill/libc8/actions/workflows/clang-format.yml"><img src="https://github.com/bmoneill/libc8/actions/workflows/clang-format.yml/badge.svg?branch=main" alt="Clang-format status"></a>
    <a href="https://coveralls.io/github/bmoneill/libc8?branch=main"><img src="https://coveralls.io/repos/github/bmoneill/libc8/badge.svg?branch=main" alt="Coverage Status"></a>
</div>

## Table of contents

- [Overview](#overview)
- [Terminology](#terminology)
- [Building](#building)
  - [Using the library](#using-the-library)
  - [Graphics](#graphics)
- [Testing](#testing)
- [Benchmark](#benchmark)
- [Showcase](#showcase)
- [Further reading](#further-reading)
- [Bugs](#bugs)
- [License](#license)

## Overview

`libc8` provides tools for interpreting, assembling, and disassembling
CHIP-8 and SCHIP programs. It is also possible to utilize this library
in other software (e.g. an arcade program with support for multiple
architectures).

In-depth overviews of the [interpreter](docs/chip8.md), [assembler](docs/chip8as.md),
and [disassembler](docs/chip8dis.md) are available in [docs/](https://github.com/bmoneill/libc8/tree/main/docs). Library
documentation is available on the [GitHub Pages site](https://bmoneill.github.io/libc8).

| Feature                                                                       | Status |
| ----------------------------------------------------------------------------- | :----: |
| CHIP-8 instructions fully implemented\*                                       |   ✅   |
| SCHIP 1.1 instructions fully implemented\*                                    |   ✅   |
| XO-CHIP instructions fully implemented                                        |   ❌   |
| **Interpreter**: Full sound support                                           |   ✅   |
| **Interpreter**: Support for common quirks                                    |   ✅   |
| **Interpreter**: Custom color palettes                                        |   ✅   |
| **Interpreter**: Support for various fonts                                    |   ✅   |
| **Debug mode**: Step, continue, and breakpoints                               |   ✅   |
| **Debug mode**: Print attributes such as PC, stack, value at an address, etc. |   ✅   |
| **Debug mode**: Set attributes                                                |   ✅   |
| **Debug mode**: Load and save program state                                   |   ✅   |
| **Assembler**: Strings, 16-bit data words, and data bytes                     |   ✅   |
| **Assembler**: Labels                                                         |   ✅   |
| **Disassembler**: Address printing                                            |   ✅   |
| **Disassembler**: Label generation                                            |   ✅   |

> [!NOTE]
> CI runs [Timendus's CHIP-8 test suite](https://github.com/Timendus/chip8-test-suite)
> for CHIP-8 and SUPER-CHIP. Modern SUPER-CHIP behaviour needs the `r` (display
> wait) quirk disabled (`-s -q csj`), and legacy SUPER-CHIP low resolution
> scrolling is not implemented. XO-CHIP is not supported.

## Terminology

Throughout the code and documentation, shorthand terms are used to refer to specific
components and attributes related to CHIP-8. The table below describes some
of these terms in detail:

| Term   | Definition                                      |
| ------ | ----------------------------------------------- |
| `A`    | The first nibble (`0xF000`) in an instruction   |
| `X`    | The second nibble (`0x0F00`) in an instruction  |
| `Y`    | The third nibble (`0x00F0`) in an instruction   |
| `B`    | The fourth nibble (`0x000F`) in an instruction  |
| `KK`   | The second byte (`0x00FF`) in an instruction    |
| `NNN`  | The last 3 nibbles (`0x0FFF`) in an instruction |
| `I`    | The explicit value of the `I` register          |
| `[I]`  | A pointer to memory starting at address `I`     |
| `K`    | Register number to store next keypress          |
| `F`    | Address where font data begins                  |
| `HF`   | Address where high-resolution font data begins  |
| `R[X]` | HP-48 flag register                             |

You should also take a look at the quirks section in the [interpreter docs](docs/chip8.md)
for quirk identifiers and what they mean.

## Building

Building is only officially supported on Linux and macOS, but it should be
possible to build on Windows with minimal difficulty.

You must have the following installed. On Windows, WSL or MinGW may be used to
build and install the library.

- CMake 3.16 or newer
- A C99-compatible C compiler (e.g. GCC or Clang)
- SDL2 and SDL2_mixer 2.6 or newer (unless using `-DSDL2=OFF`)
- ncurses (only for `-DNCURSES=ON`)
- Xlib (only for `-DX11=ON`)
- Ruby (only for `-DTEST=ON`)

### Flags

- `-DTEST=ON` - Build the test suite.
- `-DSANITIZE=ON` - Build with AddressSanitizer and UndefinedBehaviorSanitizer.
- `-DTOOLS=OFF` - Do not build the example tools (`chip8`, `chip8as`, and `chip8dis`).
- `-DSDL2=OFF` - Do not use SDL2 for graphics (required for NCURSES or custom graphics).
  The tools need a graphics library, so this must be used with either
  `-DNCURSES=ON` or `-DTOOLS=OFF`.
- `-DNCURSES=ON` - Use ncurses for graphics instead of SDL2.
- `-DX11=ON` - Use X11 for keyboard event handling (used alongside NCURSES).
  This will change the keyboard delay rate for your entire desktop, so use with
  caution.
- `-DHOMEBREW=OFF` - Do not assume SDL2 is installed via Homebrew if you are using
  macOS.

### Linux / macOS Build Instructions

```bash
cmake -S . -B build # flags...
cmake --build build
sudo cmake --install build
```

This will build and install libc8 as well as the example tools. To install
somewhere other than `/usr/local`, add `--prefix <directory>` to the last command.

On Linux, run `sudo ldconfig` after installing to `/usr/local` for the first time.
Otherwise, programs that link to libc8 may fail to find the shared library.

### Using the library

A [pkg-config](https://www.freedesktop.org/wiki/Software/pkg-config/) file is
installed along with the shared and static libraries:

```bash
cc example.c $(pkg-config --cflags --libs libc8)
```

Add `--static` when linking to the static library. The headers may be included
from both C and C++. Functions that can fail return one of the error codes in
[error.h](https://github.com/bmoneill/libc8/blob/main/src/c8/error.h).

### Graphics

Graphics may be rendered using SDL2 or ncurses. SDL2 is the default graphics library.
To use ncurses, you must add the following flags to cmake: `-DSDL2=OFF -DNCURSES=ON`.
The ncurses-based graphical environment has no support for colors or sound.

The terminal environment does not allow for very good keyboard event handling, so
keyboard input in ncurses by default is very unreliable. If you are using X11,
the X11 flag (`-DX11=ON`) may be set in order to get somewhat reliable key event
handling.

> [!CAUTION]
> The X11 flag will change the keyboard delay rate for your **entire desktop**.
> This means that, while `chip8` is running (and after if it exits improperly),
> **all keyboard input** throughout your X11 session will have an
> **unusably high repeat rate for normal keyboard use**.

If you would like to use a different graphics library, run `cmake` with
`-DSDL2=OFF -DTOOLS=OFF` and link your program with the static library (in
`build/src`). The shared library may use its own placeholder functions instead of
yours. You must implement all of these functions with your
preferred graphics library, or your program may not link. They are declared in
[c8/graphics.h](https://bmoneill.github.io/libc8/graphics_8h.html):

- `int c8_init_graphics(void)` - Initialize graphics. `c8_simulate()` does not
  call this, so call it yourself first.
- `int c8_deinit_graphics(void)` - Deinitialize graphics. This is called by
  `c8_deinit()`.
- `int c8_render(C8_Display *, int *)` - Draw the display using the given
  background and foreground colors (24-bit RGB).
- `int c8_tick(int *)` - Set the state (1 if pressed, 0 if not) of each of the 18
  keys. The first 16 are the CHIP-8 keys, and the last two enable and disable debug
  mode.
- `int c8_sound_play(void)` - Play sound until `c8_sound_stop()` is called.
- `int c8_sound_stop(void)` - Stop the sound.

`c8_tick()` must return `-2` to quit, `-1` if no CHIP-8 key was released, or the
value of the key that was released (`0` to `15`). All of the other functions must
return `0` on success and a negative value on failure.

**Note**: the example tools can not be built without SDL2 or ncurses.

## Testing

Testing is done using
[ctest](https://cmake.org/cmake/help/latest/manual/ctest.1.html) and
[Unity](https://github.com/ThrowTheSwitch/Unity), which is included as a
submodule. Ruby is required to generate the test runners.

`test/test_suite.c` runs the ROMs of the CHIP-8 test suite, also included as a
submodule, and compares the final screens with those in `test/data/suite`. After
an intended change, run the `suite_tests` binary with `C8_SUITE_UPDATE=1` set to
rewrite them, and check the differences by eye.

```bash
git submodule update --init
cmake -S . -B build -DTEST=ON
cmake --build build
cd build
ctest --verbose
```

## Benchmark

libc8 compared with the interpreter core of
[Octo](https://github.com/JohnEarnest/Octo) (`js/emulator.js` at
[`76f816c`](https://github.com/JohnEarnest/Octo/blob/76f816c8e36891478e1caf5209d85a95d16a38dc/js/emulator.js)),
run headless in Node.js 26.5.0 without Octo's web front end.

### Speed

Millions of CHIP-8 instructions executed per second, without rendering, timers or
a speed limit. `chip8` itself runs 720 instructions per second unless `-c` is
given.

| Workload                                        | libc8, default build | libc8, `-DCMAKE_BUILD_TYPE=Release` | Octo core |
| ----------------------------------------------- | :------------------: | :---------------------------------: | :-------: |
| Arithmetic, logic, skips, memory, calls         |         106          |                 193                 |    56     |
| Mostly sprite drawing (8x5 sprites with `DXYN`) |          15          |                 52                  |    23     |

Measured on an Apple A18 Pro (macOS 27.3.1, Apple clang 21) by calling each
interpreter's instruction function in a loop over the same small synthetic
programs. Each figure is the median of three rounds, alternating between the
three builds, where a round is the median of five runs of 100 million
instructions. Treat them as rough: an earlier session on the same machine
measured some of them at less than half, and results will differ between
machines and programs. To run it yourself, see [bench/](bench/README.md).

### Quirks

Results of the quirks ROM in
[Timendus's CHIP-8 test suite](https://github.com/Timendus/chip8-test-suite)
(v4.3), shown as **libc8 / Octo**. Both were given the same quirk settings.

| Quirk              | CHIP-8 (`-q vmcr`) | Modern SUPER-CHIP (`-s -q csj`) | Legacy SUPER-CHIP (`-s -q csjr`) |
| ------------------ | :----------------: | :-----------------------------: | :------------------------------: |
| `v` (VF reset)     |      ✅ / ✅       |             ✅ / ✅             |             ✅ / ✅              |
| `m` (memory)       |      ✅ / ✅       |             ✅ / ✅             |             ✅ / ✅              |
| `r` (display wait) |       ✅ / –       |             ✅ / –              |              ✅ / –              |
| `c` (clipping)     |      ✅ / ✅       |             ✅ / ✅             |             ✅ / ✅              |
| `s` (shifting)     |      ✅ / ✅       |             ✅ / ✅             |             ✅ / ✅              |
| `j` (jumping)      |      ✅ / ✅       |             ✅ / ✅             |             ✅ / ✅              |

### Test suite

Also shown as **libc8 / Octo**.

| Test                    |  CHIP-8   | Modern SUPER-CHIP |    Legacy SUPER-CHIP     |
| ----------------------- | :-------: | :---------------: | :----------------------: |
| CHIP-8 logo             |  ✅ / ✅  |                   |                          |
| IBM logo                |  ✅ / ✅  |                   |                          |
| Corax+ opcodes          |  ✅ / ✅  |                   |                          |
| Flags                   |  ✅ / ✅  |                   |                          |
| Quirks                  | see above |     see above     |        see above         |
| Keypad, key down and up |  ✅ / ✅  |                   |                          |
| Keypad, wait for key    |  ✅ / –   |                   |                          |
| Beep                    |  ✅ / ✅  |                   |                          |
| Scrolling, low res      |           |      ✅ / ✅      | ❌ (not implemented) / – |
| Scrolling, high res     |           |      ✅ / ✅      |                          |

– means not measured: display wait and waiting for a key are handled by Octo's
front end, not its core. Empty cells were not run. Neither was tested with
XO-CHIP, which libc8 does not support.

## Showcase

The libc8 CHIP-8 interpreter running [Outlaw by John Earnest](https://johnearnest.github.io/chip8Archive/play.html?p=outlaw):

![libc8 running outlaw](https://oneill.sh/img/libc8-outlaw.gif)

## Further Reading

- [Cowgod's Chip-8 Technical Reference](http://devernay.free.fr/hacks/chip8/C8TECH10.HTM)
- [S-CHIP 1.1 Reference](http://devernay.free.fr/hacks/chip8/schip.txt)
- [Octo](https://github.com/JohnEarnest/Octo)
- [CHIP-8 Extensions and Compatibility](https://chip-8.github.io/extensions/)
- [Timendus's CHIP-8 Test Suite](https://github.com/Timendus/chip8-test-suite)

## Bugs

If you find a bug, submit an issue, PR, or email me with a description and/or patch.

## License

Copyright (c) 2019-2026 Ben O'Neill <ben@oneill.sh>. This work is released under
the terms of the MIT License. See [LICENSE](https://github.com/bmoneill/libc8/blob/main/LICENSE) for the license terms.
