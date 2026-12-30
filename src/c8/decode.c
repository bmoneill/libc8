/**
 * @file c8/decode.c
 *
 * Stuff for disassembling bytecode.
 */

#include "decode.h"

#include "common.h"
#include "private/exception.h"
#include "private/symbol.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define C8_DEFINE_LABELS   (args & C8_DECODE_DEFINE_LABELS)
#define C8_PRINT_ADDRESSES (args & C8_DECODE_PRINT_ADDRESSES)
#define C8_RESULT_SIZE     32
#define C8_ROM_SIZE_MAX    (C8_MEMSIZE - C8_PROG_START)

C8_STATIC void c8_find_labels(const uint8_t*, int, uint16_t*);

static char    result[C8_RESULT_SIZE];

/**
 * @brief Convert bytecode from `input` to assembly and writes it to `output`.
 *
 * `C8_DECODE_PRINT_ADDRESSES` should be OR'd to args to print addresses before each
 * assembly instruction.
 *
 * `C8_DECODE_DEFINE_LABELS` should be OR'd to args to define labels.
 *
 * `input` is read from its current position and does not have to be seekable.
 * Nothing is written to `output` if it can not be read or is larger than the
 * memory available to a ROM.
 *
 * Bytes which are not part of a whole instruction are written as `.DB`. These are
 * the last byte of a ROM with an odd size, and both bytes of an instruction with
 * a label pointing to its second byte.
 *
 * @param input the CHIP-8 ROM file to disassemble
 * @param output the file to write the assembly to
 * @param args 0 with `C8_DECODE_PRINT_ADDRESSES` and/or `C8_DECODE_DEFINE_LABELS`
 * optionally OR'd
 *
 * @return 0 if success, C8_IO_EXCEPTION or C8_INVALID_PARAMETER_EXCEPTION on error.
 */
int c8_decode(FILE* input, FILE* output, int args) {
    uint8_t  rom[C8_ROM_SIZE_MAX + 1]; // Extra byte to detect ROMs that are too big
    uint16_t labelMap[C8_MEMSIZE] = { 0 };
    int      size                 = fread(rom, 1, sizeof(rom), input);

    if (ferror(input)) {
        C8_EXCEPTION(C8_IO_EXCEPTION, "Error occurred while reading ROM file.");
        return C8_IO_EXCEPTION;
    }

    if (size > C8_ROM_SIZE_MAX) {
        C8_EXCEPTION(C8_INVALID_PARAMETER_EXCEPTION,
                     "ROM file too big (maximum is %d bytes).",
                     C8_ROM_SIZE_MAX);
        return C8_INVALID_PARAMETER_EXCEPTION;
    }

    if (C8_DEFINE_LABELS) {
        c8_find_labels(rom, size, labelMap);
    }

    int i = 0;
    while (i < size) {
        int addr = C8_PROG_START + i;

        if (labelMap[addr]) {
            fprintf(output, "label%d:\n", labelMap[addr]);
        }

        if (C8_PRINT_ADDRESSES) {
            fprintf(output, "%03x: ", addr);
        }

        if (i % 2 != 0 || i + 1 == size || labelMap[addr + 1]) {
            fprintf(output, ".DB 0x%02X\n", rom[i]);
            i++;
        } else {
            uint16_t ins = (rom[i] << 8) | rom[i + 1];
            fprintf(output, "%s\n", c8_decode_instruction(ins, labelMap));
            i += 2;
        }
    }

    if (fflush(output) != 0 || ferror(output)) {
        C8_EXCEPTION(C8_IO_EXCEPTION, "Error occurred while writing assembly.");
        return C8_IO_EXCEPTION;
    }
    return 0;
}

/**
 * @brief Decode `in` and return its assembly value.
 *
 * Gets the assembly value of instruction `in`, stores it in the static
 * variable `result`, and returns `result`. The next call overwrites it.
 *
 * If `label_map` is not `NULL`, it should point to an aray of size `MEMSIZE`,
 * with all "labeled" elements set to a unique, non-zero integer. All other
 * elements should be zero.
 *
 * If `label_map` is not `NULL`, `label_map[nnn]` is greater than 0, and the
 * instruction contains a nnn argument, a label name will be generated and used
 * in the resulting string.
 *
 * @param in The instruction to decode
 * @param label_map The label map (can be NULL for no labels)
 *
 * @return `result` containing the associated assembly instruction
 */
char* c8_decode_instruction(uint16_t in, uint16_t* label_map) {
    C8_EXPAND(in);
    memset(result, 0, 16);

    for (int i = 0; c8_formats[i].cmd != C8_I_NULL; i++) {
        if (C8_A(c8_formats[i].base) == C8_A(in)) {
            // Ensure that all non-parameter nibbles match base
            uint16_t mask = 0xFFFF;
            for (int j = 0; j < c8_formats[i].pcount; j++) {
                mask ^= c8_formats[i].pmask[j];
            }

            if ((in & mask) == c8_formats[i].base) {
                snprintf(result, C8_RESULT_SIZE, "%s", c8_instructionStrings[c8_formats[i].cmd]);

                int idx = strlen(result);
                for (int j = 0; j < c8_formats[i].pcount; j++) {
                    if (j > 0) {
                        snprintf(result + idx, C8_RESULT_SIZE - idx, ",");
                        idx++;
                    }
                    switch (c8_formats[i].ptype[j]) {
                    case C8_SYM_INT12:
                        if (label_map && label_map[nnn]) {
                            snprintf(result + idx,
                                     C8_RESULT_SIZE - idx,
                                     " label%d",
                                     label_map[nnn]);
                        } else {
                            snprintf(result + idx, C8_RESULT_SIZE - idx, " $%03X", nnn);
                        }
                        break;
                    case C8_SYM_INT8:
                        snprintf(result + idx,
                                 C8_RESULT_SIZE - idx,
                                 " 0x%02X",
                                 (in & c8_formats[i].pmask[j]) >> c8_shift(c8_formats[i].pmask[j]));
                        break;
                    case C8_SYM_INT4:
                        snprintf(result + idx,
                                 C8_RESULT_SIZE - idx,
                                 " 0x%01X",
                                 (in & c8_formats[i].pmask[j]) >> c8_shift(c8_formats[i].pmask[j]));
                        break;
                    case C8_SYM_V:
                        snprintf(result + idx,
                                 C8_RESULT_SIZE - idx,
                                 " V%01X",
                                 (in & c8_formats[i].pmask[j]) >> c8_shift(c8_formats[i].pmask[j]));
                        break;
                    default:
                        snprintf(result + idx,
                                 C8_RESULT_SIZE - idx,
                                 " %s",
                                 c8_identifierStrings[c8_formats[i].ptype[j]]);
                        break;
                    }
                    idx = strlen(result);
                }
                return result;
            }
        }
    }

    snprintf(result, C8_RESULT_SIZE, ".DW 0x%04X", in);
    return result;
}

/**
 * @brief Returns the value to jump to if `n` is a jump instruction, or 0.
 *
 * @param in The instruction to check
 *
 * @return `in`'s `nnn` value if it exists, 0 otherwise.
 */
uint16_t c8_jump(uint16_t in) {
    uint16_t a = C8_A(in);

    if (a == 0x1 || a == 0x2 || a == 0xa || a == 0xb) {
        return C8_NNN(in);
    }
    return 0;
}

/**
 * @brief Generate labels from `rom` and add labels to `labelMap`.
 *
 * This function finds jump instructions in `rom` and labels each address they
 * use that is inside the ROM. Labels are numbered from 1 in address order.
 *
 * @param rom the ROM to get labels from
 * @param size the size of the ROM in bytes
 * @param labelMap where to store the labels (`C8_MEMSIZE` zeroed elements)
 */
C8_STATIC void c8_find_labels(const uint8_t* rom, int size, uint16_t* labelMap) {
    int      end   = C8_PROG_START + size;
    uint16_t count = 0;

    for (int i = 0; i + 1 < size; i += 2) {
        uint16_t to = c8_jump((rom[i] << 8) | rom[i + 1]);
        if (to >= C8_PROG_START && to < end) {
            labelMap[to] = 1;
        }
    }

    for (int addr = C8_PROG_START; addr < end; addr++) {
        if (labelMap[addr]) {
            labelMap[addr] = ++count;
        }
    }
}
