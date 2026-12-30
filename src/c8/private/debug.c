/**
 * @file c8/private/debug.c
 * @note NOT EXPORTED
 *
 * Stuff related to debug mode.
 */

#include "debug.h"

#include "../chip8.h"
#include "../decode.h"
#include "../font.h"
#include "../graphics.h"
#include "exception.h"
#include "util.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Maximum length of a command, including the terminating null character
 */
#define C8_DEBUG_COMMAND_SIZE 512

/**
 * @brief All flags that represent quirks
 */
#define C8_QUIRK_FLAGS                                                                             \
    (C8_FLAG_QUIRK_VF_RESET | C8_FLAG_QUIRK_MEMORY | C8_FLAG_QUIRK_CLIPPING                        \
     | C8_FLAG_QUIRK_SHIFTING | C8_FLAG_QUIRK_JUMPING | C8_FLAG_QUIRK_VBLANK)

C8_STATIC int  c8_get_command(C8_Command*, char*);
C8_STATIC int  c8_load_file_arg(C8_Command*, char*);
C8_STATIC int  c8_load_flags(C8*, const char*);
C8_STATIC int  c8_load_state(C8*, const char*);
C8_STATIC int  c8_max_value(C8_ArgIdentifier);
C8_STATIC int  c8_parse_address(C8_Arg*, const char*);
C8_STATIC int  c8_parse_arg(C8_Command*, char*);
C8_STATIC int  c8_parse_attribute(C8_Arg*, const char*);
C8_STATIC int  c8_parse_value(const char*);
C8_STATIC void c8_print_help(void);
C8_STATIC void c8_print_r_registers(const C8*);
C8_STATIC void c8_print_stack(const C8*);
C8_STATIC void c8_print_v_registers(const C8*);
C8_STATIC void c8_print_value(C8*, const C8_Command*);
C8_STATIC int  c8_read_int(FILE*, int);
C8_STATIC int  c8_run_command(C8*, const C8_Command*);
C8_STATIC int  c8_save_flags(const C8*, const char*);
C8_STATIC int  c8_save_state(const C8*, const char*);
C8_STATIC int  c8_set_value(C8*, const C8_Command*);
C8_STATIC void c8_update_sound(int, int);
C8_STATIC void c8_write_int(FILE*, int, int);

/**
 * These are string values of all possible argument, ordered to match the
 * C8_Argument enumerator.
 */
const char* c8_args[] = {
    "SP", "DT", "ST", "PC", "I", "VK", "stack", "bg", "fg", "sfont", "bfont", "quirks",
};

/**
 * These are string values of all possible commands, ordered to match the
 * C8_Command enumerator.
 */
const char* c8_cmds[] = {
    "break", "rmbreak", "continue", "next", "set",       "load",
    "save",  "print",   "help",     "quit", "loadflags", "saveflags",
};

/**
 * @brief Debug command line loop.
 *
 * This function parses user commands from stdin and prints the result until
 * one of the following conditions is met:
 *
 * - continue command is evaluated (return `C8_DEBUG_CONTINUE`)
 *
 * - quit command is evaluated (return `C8_DEBUG_QUIT`)
 *
 * - next command is evaluated (return `C8_DEBUG_STEP`)
 *
 * @param c8 the current CHIP-8 state
 * @return `C8_DEBUG_CONTINUE`, `C8_DEBUG_STEP`, or `C8_DEBUG_QUIT`
 */
C8_DebugState c8_debug_repl(C8* c8) {
    char       buf[C8_DEBUG_COMMAND_SIZE];
    C8_Command cmd;
    int        c;
    int        i = 0;

    printf("debug > ");
    while ((c = getchar()) != EOF) {
        if (c != '\n') {
            /* Anything that doesn't fit is dropped until the end of the line */
            if (i < C8_DEBUG_COMMAND_SIZE) {
                buf[i++] = c;
            }
            continue;
        }

        if (i == C8_DEBUG_COMMAND_SIZE) {
            printf("Command too long\n");
        } else {
            buf[i] = '\0';
            if (c8_get_command(&cmd, buf) == 0) {
                int result = c8_run_command(c8, &cmd);
                if (result != 0) {
                    return result;
                }
            }
        }
        printf("debug > ");
        i = 0;
    }

    return C8_DEBUG_QUIT; // EOF
}

/**
 * @brief Check if breakpoint exists at address pc
 *
 * This function checks if there is a breakpoint set at the
 * specified program counter (pc) address in the `C8` structure.
 * It returns 1 if a breakpoint exists at that address,
 * and 0 if no breakpoint is set.
 *
 * @param c8 `C8` to check breakpoints of
 * @param pc address to check for breakpoint at
 * @return 1 if yes, 0 if no
 */
int c8_has_breakpoint(C8* c8, uint16_t pc) { return pc < C8_MEMSIZE && c8->breakpoints[pc]; }

/**
 * @brief Parse command from string `s` and store in `cmd`.
 *
 * This function attempts to match the command string `s` against
 * a predefined list of commands. If a match is found, it populates
 * the `cmd` structure with the command ID and any associated arguments.
 * If not, or if the arguments are invalid, the reason is printed.
 *
 * @param cmd where to store the command attributes
 * @param s command string
 * @return 0 if successful, non-zero error code if not
 */
C8_STATIC int c8_get_command(C8_Command* cmd, char* s) {
    int numCmds = (int) sizeof(c8_cmds) / sizeof(c8_cmds[0]);

    /* reset cmd */
    cmd->id          = C8_CMD_NONE;
    cmd->arg.value.i = -1;
    cmd->arg.type    = C8_ARG_NONE;
    cmd->setValue    = -1;

    while (isspace((unsigned char) *s)) {
        s++;
    }

    for (int i = 0; i < numCmds; i++) {
        const char* full = c8_cmds[i];
        size_t      len  = strlen(full);

        if (!strncmp(s, full, len) && (s[len] == '\0' || isspace((unsigned char) s[len]))) {
            /* Full cmd */
            cmd->id = (C8_CommandIdentifier) i;

            s += len;
            while (isspace((unsigned char) *s)) {
                s++;
            }
            return c8_parse_arg(cmd, *s ? c8_trim(s) : s);
        }
    }

    printf("Invalid command\n");
    return C8_INVALID_PARAMETER_EXCEPTION; // Unknown command
}

/**
 * @brief Load flag registers from file.
 *
 * @param c8 struct to load to
 * @param path path to load from
 *
 * @return 0 on success, C8_IO_EXCEPTION on failure
 */
C8_STATIC int c8_load_flags(C8* c8, const char* path) {
    uint8_t flags[8];
    FILE*   f = fopen(path, "rb");
    if (!f) {
        return C8_IO_EXCEPTION;
    }

    int ret = fread(flags, 1, 8, f);
    if (ret != 8) {
        fclose(f);
        return C8_IO_EXCEPTION;
    }
    fclose(f);
    memcpy(c8->R, flags, 8);
    return 0;
}

/**
 * @brief Load `C8` from file.
 *
 * `c8` is only modified if the whole file is valid. The pressed keys, the
 * running state, and the debug and verbose flags are not part of the file, so
 * they keep their current values.
 *
 * @see c8_save_state for the file format
 *
 * @param c8 struct to load to
 * @param path path to load from
 *
 * @return 0 on success, C8_IO_EXCEPTION or C8_INVALID_STATE_EXCEPTION on failure.
 */
C8_STATIC int c8_load_state(C8* c8, const char* path) {
    C8    state = *c8;
    char  magic[4];
    int   version;
    int   ret;
    FILE* f = fopen(path, "rb");
    if (!f) {
        return C8_IO_EXCEPTION;
    }

    if (fread(magic, 1, 4, f) != 4 || memcmp(magic, C8_STATE_MAGIC, 4)) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION,
                     "Not a state file, or saved by an older version of libc8: %s",
                     path);
        fclose(f);
        return C8_INVALID_STATE_EXCEPTION;
    }

    version = c8_read_int(f, 2);
    if (version != C8_STATE_VERSION) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION, "Unsupported state file version: %d", version);
        fclose(f);
        return C8_INVALID_STATE_EXCEPTION;
    }

    for (int i = 0; i < C8_MEMSIZE; i++) {
        state.mem[i] = c8_read_int(f, 1);
    }
    for (int i = 0; i < 8; i++) {
        state.R[i] = c8_read_int(f, 1);
    }
    for (int i = 0; i < 16; i++) {
        state.V[i] = c8_read_int(f, 1);
    }
    for (int i = 0; i < C8_STACK_SIZE; i++) {
        state.stack[i] = c8_read_int(f, 2);
    }
    state.sp             = c8_read_int(f, 1);
    state.dt             = c8_read_int(f, 1);
    state.st             = c8_read_int(f, 1);
    state.pc             = c8_read_int(f, 2);
    state.I              = c8_read_int(f, 2);
    state.VK             = c8_read_int(f, 1);
    state.tickSpeed      = c8_read_int(f, 4);
    state.waitingForKey  = c8_read_int(f, 1);
    state.waitingForDraw = c8_read_int(f, 1);
    state.mode           = c8_read_int(f, 1);
    state.flags          = (c8->flags & ~C8_QUIRK_FLAGS) | (c8_read_int(f, 1) & C8_QUIRK_FLAGS);
    for (int i = 0; i < 2; i++) {
        state.fonts[i] = c8_read_int(f, 1);
    }
    for (int i = 0; i < 2; i++) {
        state.colors[i] = c8_read_int(f, 3);
    }
    for (int i = 0; i < C8_MEMSIZE; i++) {
        state.breakpoints[i] = c8_read_int(f, 1);
    }
    state.display.mode = c8_read_int(f, 1);
    for (int i = 0; i < C8_HIGH_DISPLAY_WIDTH * C8_HIGH_DISPLAY_HEIGHT; i++) {
        state.display.p[i] = c8_read_int(f, 1);
    }

    if (feof(f) || ferror(f) || getc(f) != EOF) {
        C8_EXCEPTION(C8_IO_EXCEPTION, "State file has the wrong size: %s", path);
        fclose(f);
        return C8_IO_EXCEPTION;
    }
    fclose(f);

    if ((ret = c8_validate(&state)) != 0) {
        return ret;
    }

    c8_update_sound(c8->st, state.st);
    *c8 = state;
    return 0;
}

/**
 * Load a file path string into cmd. This does not check
 * whether the file exists or can be read from.
 *
 * @param cmd where to store the path
 * @param arg the argument to store
 *
 * @return 0
 */
C8_STATIC int c8_load_file_arg(C8_Command* cmd, char* arg) {
    cmd->arg.type    = C8_ARG_FILE;
    cmd->arg.value.s = c8_trim(arg);
    return 0;
}

/**
 * @brief Get the maximum value that `set` can store in an attribute.
 *
 * @param type the attribute
 *
 * @return the maximum value, or -1 if the attribute cannot be set to a number
 */
C8_STATIC int c8_max_value(C8_ArgIdentifier type) {
    switch (type) {
    case C8_ARG_SP:
        return C8_STACK_SIZE;
    case C8_ARG_PC:
        return C8_MEMSIZE - 2; // Instructions are 2 bytes
    case C8_ARG_I:
        return C8_MEMSIZE - 1;
    case C8_ARG_VK:
        return 0xF;
    case C8_ARG_DT:
    case C8_ARG_ST:
    case C8_ARG_V:
    case C8_ARG_R:
    case C8_ARG_ADDR:
        return 0xFF;
    case C8_ARG_BG:
    case C8_ARG_FG:
        return 0xFFFFFF;
    default:
        return -1;
    }
}

/**
 * @brief Parse a memory address.
 *
 * @param arg where to store the address
 * @param s string to parse
 *
 * @return 0 if success, C8_INVALID_PARAMETER_EXCEPTION otherwise
 */
C8_STATIC int c8_parse_address(C8_Arg* arg, const char* s) {
    int addr = c8_parse_value(s);

    if (addr < 0) {
        printf("Invalid argument: %s\n", s);
        return C8_INVALID_PARAMETER_EXCEPTION;
    }
    if (addr >= C8_MEMSIZE) {
        printf("Address out of range: %s\n", s);
        return C8_INVALID_PARAMETER_EXCEPTION;
    }

    arg->type    = C8_ARG_ADDR;
    arg->value.i = addr;
    return 0;
}

/**
 * @brief Parse arguments.
 *
 * If the arguments are invalid, this prints the reason.
 *
 * @param cmd where to store the argument (cmd->id must be correct)
 * @param s arg string (user input after command)
 *
 * @return 0 if success, C8_INVALID_PARAMETER_EXCEPTION otherwise
 */
C8_STATIC int c8_parse_arg(C8_Command* cmd, char* s) {
    C8_Arg* arg   = &cmd->arg;
    char*   value = s;

    arg->type     = C8_ARG_NONE;
    arg->value.i  = -1;

    switch (cmd->id) {
    case C8_CMD_LOAD:
    case C8_CMD_SAVE:
    case C8_CMD_LOADFLAGS:
    case C8_CMD_SAVEFLAGS:
        if (*s == '\0') {
            printf("Not enough arguments.\n");
            return C8_INVALID_PARAMETER_EXCEPTION;
        }
        return c8_load_file_arg(cmd, s);
    case C8_CMD_ADD_BREAKPOINT:
    case C8_CMD_RM_BREAKPOINT:
        return *s ? c8_parse_address(arg, s) : 0;
    case C8_CMD_PRINT:
        return *s ? c8_parse_attribute(arg, s) : 0;
    case C8_CMD_SET:
        break;
    default:
        if (*s) {
            printf("Invalid argument: %s\n", s);
            return C8_INVALID_PARAMETER_EXCEPTION;
        }
        return 0;
    }

    /* Split attribute to set and value to set it to */
    while (*value && !isspace((unsigned char) *value)) {
        value++;
    }
    while (isspace((unsigned char) *value)) {
        *value++ = '\0';
    }

    if (*value == '\0') {
        printf("Not enough arguments.\n");
        return C8_INVALID_PARAMETER_EXCEPTION;
    }

    if (c8_parse_attribute(arg, s)) {
        return C8_INVALID_PARAMETER_EXCEPTION;
    }

    switch (arg->type) {
    case C8_ARG_QUIRKS:
    case C8_ARG_SFONT:
    case C8_ARG_BFONT:
        arg->value.s = value;
        return 0;
    default:
        break;
    }

    if (c8_max_value(arg->type) == -1
        || ((arg->type == C8_ARG_V || arg->type == C8_ARG_R) && arg->value.i == -1)) {
        /* Stack, or all registers */
        printf("Cannot set attribute: %s\n", s);
        arg->type = C8_ARG_NONE;
        return C8_INVALID_PARAMETER_EXCEPTION;
    }

    cmd->setValue = c8_parse_value(value);
    if (cmd->setValue == -1) {
        printf("Invalid value: %s\n", value);
        return C8_INVALID_PARAMETER_EXCEPTION;
    }

    return 0;
}

/**
 * @brief Parse an attribute to print or set.
 *
 * @param arg where to store the attribute
 * @param s string to parse
 *
 * @return 0 if success, C8_INVALID_PARAMETER_EXCEPTION otherwise
 */
C8_STATIC int c8_parse_attribute(C8_Arg* arg, const char* s) {
    int argsCount = sizeof(c8_args) / sizeof(c8_args[0]);

    /* Try to match with keywords. This must be done first since VK is not a V register */
    for (int i = 0; i < argsCount; i++) {
        if (!strcmp(s, c8_args[i])) {
            arg->type = (C8_ArgIdentifier) i;
            return 0;
        }
    }
    if (!strcmp(s, "K")) {
        arg->type = C8_ARG_VK;
        return 0;
    }

    if (s[0] == 'V' || s[0] == 'R') {
        int count = s[0] == 'V' ? 16 : 8;
        int reg   = s[1] ? c8_hex_to_int(s[1]) : -1;

        if (s[1] && (reg == -1 || reg >= count || s[2])) {
            printf("Invalid register: %s\n", s);
            return C8_INVALID_PARAMETER_EXCEPTION;
        }

        /* All registers if there is no index */
        arg->type    = s[0] == 'V' ? C8_ARG_V : C8_ARG_R;
        arg->value.i = reg;
        return 0;
    }

    return c8_parse_address(arg, s);
}

/**
 * @brief Parse decimal, hexadecimal, or binary integer from `s`
 *
 * Assumes decimal unless `s` starts with `$`, `x`, or `0x` (hexadecimal), or
 * `0b` (binary). The whole string must be a number no larger than 0xFFFFFF,
 * which is the largest value of any attribute.
 *
 * @param s string to parse
 *
 * @return -1 if failed, otherwise whatever the value is
 */
C8_STATIC int c8_parse_value(const char* s) {
    int base   = 10;
    int result = 0;

    if (s[0] == '$' || toupper((unsigned char) s[0]) == 'X') {
        base = 16;
        s++;
    } else if (s[0] == '0' && toupper((unsigned char) s[1]) == 'X') {
        base = 16;
        s += 2;
    } else if (s[0] == '0' && toupper((unsigned char) s[1]) == 'B') {
        base = 2;
        s += 2;
    }

    if (*s == '\0') {
        return -1;
    }

    for (; *s; s++) {
        int digit = c8_hex_to_int(*s);
        if (digit == -1 || digit >= base) {
            return -1;
        }
        result = result * base + digit;
        if (result > 0xFFFFFF) {
            return -1;
        }
    }

    return result;
}

/**
 * @brief Print the help string.
 */
C8_STATIC void c8_print_help(void) { printf("%s", C8_DEBUG_HELP_STRING); }

/**
 * @brief print quirk identifiers in `flags`
 *
 * @param flags flags to get enabled quirks from
 */
C8_STATIC void c8_print_quirks(int flags) {
    int f = 0;
    printf("Quirks: ");
    if (flags & C8_FLAG_QUIRK_VF_RESET) {
        f = 1;
        printf("v");
    }
    if (flags & C8_FLAG_QUIRK_MEMORY) {
        f = 1;
        printf("m");
    }
    if (flags & C8_FLAG_QUIRK_CLIPPING) {
        f = 1;
        printf("c");
    }
    if (flags & C8_FLAG_QUIRK_JUMPING) {
        f = 1;
        printf("j");
    }
    if (flags & C8_FLAG_QUIRK_SHIFTING) {
        f = 1;
        printf("s");
    }
    if (flags & C8_FLAG_QUIRK_VBLANK) {
        f = 1;
        printf("r");
    }
    if (!f) {
        printf("None");
    }
    printf("\n");
}

/**
 * @brief Print all R (flag) registers.
 *
 * @param c8 the current CHIP-8 state
 */
C8_STATIC void c8_print_r_registers(const C8* c8) {
    for (int i = 0; i < 4; i++) {
        printf("R%01X: %02X\t\t", i, c8->R[i]);
        printf("R%01X: %02X\n", i + 4, c8->R[i + 4]);
    }
}

/**
 * @brief Print all V registers (V0-Vf).
 *
 * @param c8 the current CHIP-8 state
 */
C8_STATIC void c8_print_v_registers(const C8* c8) {
    for (int i = 0; i < 8; i++) {
        printf("V%01X: %02X\t\t", i, c8->V[i]);
        printf("V%01X: %02X\n", i + 8, c8->V[i + 8]);
    }
}

/**
 * @brief Print all elements of the stack.
 *
 * @param c8 the current CHIP-8 state
 */
C8_STATIC void c8_print_stack(const C8* c8) {
    for (int i = 0; i < 8; i++) {
        printf("%01X: $%03X\t\t", i, c8->stack[i]);
        printf("%01X: $%03X\n", i + 8, c8->stack[i + 8]);
    }
}

/**
 * @brief Print the value specified by the arg in cmd.
 *
 * @param c8 the current CHIP-8 state
 * @param cmd the command structure to get the arg from
 */
C8_STATIC void c8_print_value(C8* c8, const C8_Command* cmd) {
    uint16_t pc;
    uint16_t ins;
    int      addr;

    switch (cmd->arg.type) {
    case C8_ARG_NONE:
        pc = c8->pc;
        if (pc < C8_MEMSIZE - 1) {
            ins = (((uint16_t) c8->mem[pc]) << 8) | c8->mem[pc + 1];
            printf("$%03x: %04x\t%s\n", pc, ins, c8_decode_instruction(ins, NULL));
        }
        printf("PC: %03x\t\tSP: %02x\n", c8->pc, c8->sp);
        printf("DT: %02x\t\tST: %02x\n", c8->dt, c8->st);
        printf("I:  %03x\t\tK:  V%01x\n", c8->I, c8->VK);
        printf("BG: %06x\tFG: %06x\n", c8->colors[0], c8->colors[1]);
        c8_print_fonts(c8);
        c8_print_v_registers(c8);
        c8_print_r_registers(c8);
        printf("Stack:\n");
        c8_print_stack(c8);
        c8_print_quirks(c8->flags);
        break;
    case C8_ARG_SP:
        printf("SP: %02X\n", c8->sp);
        break;
    case C8_ARG_V:
        if (cmd->arg.value.i == -1) {
            c8_print_v_registers(c8);
        } else {
            printf("V%01X: %02X\n", cmd->arg.value.i, c8->V[cmd->arg.value.i]);
        }
        break;
    case C8_ARG_R:
        if (cmd->arg.value.i == -1) {
            c8_print_r_registers(c8);
        } else {
            printf("R%01X: %02X\n", cmd->arg.value.i, c8->R[cmd->arg.value.i]);
        }
        break;
    case C8_ARG_PC:
        printf("PC: $%03X\n", c8->pc);
        break;
    case C8_ARG_DT:
        printf("DT: %02X\n", c8->dt);
        break;
    case C8_ARG_ST:
        printf("ST: %02X\n", c8->st);
        break;
    case C8_ARG_I:
        printf("I:  %03X\n", c8->I);
        break;
    case C8_ARG_VK:
        printf("VK: V%01X\n", c8->VK);
        break;
    case C8_ARG_BG:
        printf("BG: %06X\n", c8->colors[0]);
        break;
    case C8_ARG_FG:
        printf("FG: %06X\n", c8->colors[1]);
        break;
    case C8_ARG_BFONT:
        printf("BFONT: %s\n", c8_fontNames[1][c8->fonts[1]]);
        break;
    case C8_ARG_SFONT:
        printf("SFONT: %s\n", c8_fontNames[0][c8->fonts[0]]);
        break;
    case C8_ARG_QUIRKS:
        c8_print_quirks(c8->flags);
        break;
    case C8_ARG_STACK:
        c8_print_stack(c8);
        break;
    case C8_ARG_ADDR:
        addr = cmd->arg.value.i;
        if (addr == C8_MEMSIZE - 1) {
            /* Last byte in memory, so there is no instruction here */
            printf("$%03X: %02X\n", addr, c8->mem[addr]);
            break;
        }
        ins = (((uint16_t) c8->mem[addr]) << 8) | c8->mem[addr + 1];
        printf("$%03X: %04X\t%s\n", addr, ins, c8_decode_instruction(ins, NULL));
        break;
    default:
        break; // Should not be reached
    }
}

/**
 * @brief Read a little-endian unsigned integer from a file.
 *
 * Errors are not reported here. Check `feof` and `ferror` after reading.
 *
 * @param f file to read from
 * @param size size of the integer in bytes (1-4)
 *
 * @return the integer
 */
C8_STATIC int c8_read_int(FILE* f, int size) {
    uint32_t value = 0;
    for (int i = 0; i < size; i++) {
        value |= (uint32_t) (getc(f) & 0xFF) << (8 * i);
    }
    return (int) value;
}

/**
 * @brief Run the command specified in `cmd`.
 *
 * This function executes the command specified in the `cmd` structure.
 *
 * @param c8 the current CHIP-8 state
 * @param cmd the command structure containing the command ID and arguments
 * @return `C8_DEBUG_CONTINUE`, `C8_DEBUG_STEP`, `C8_DEBUG_QUIT`, or 0
 */
C8_STATIC int c8_run_command(C8* c8, const C8_Command* cmd) {
    int addr;

    switch (cmd->id) {
    case C8_CMD_ADD_BREAKPOINT:
    case C8_CMD_RM_BREAKPOINT:
        addr = cmd->arg.type == C8_ARG_NONE ? c8->pc : cmd->arg.value.i;
        if (addr >= C8_MEMSIZE) {
            printf("Address out of range: $%03X\n", addr);
            break;
        }
        c8->breakpoints[addr] = cmd->id == C8_CMD_ADD_BREAKPOINT;
        break;
    case C8_CMD_CONTINUE:
        return C8_DEBUG_CONTINUE;
    case C8_CMD_NEXT:
        return C8_DEBUG_STEP;
    case C8_CMD_LOAD:
        if (c8_load_state(c8, cmd->arg.value.s)) {
            printf("Failed to load state from %s\n", cmd->arg.value.s);
        }
        break;
    case C8_CMD_SAVE:
        if (c8_save_state(c8, cmd->arg.value.s)) {
            printf("Failed to save state to %s\n", cmd->arg.value.s);
        }
        break;
    case C8_CMD_PRINT:
        c8_print_value(c8, cmd);
        break;
    case C8_CMD_SET:
        c8_set_value(c8, cmd);
        break;
    case C8_CMD_HELP:
        c8_print_help();
        break;
    case C8_CMD_QUIT:
        return C8_DEBUG_QUIT;
    case C8_CMD_LOADFLAGS:
        if (c8_load_flags(c8, cmd->arg.value.s)) {
            printf("Failed to load flags from %s\n", cmd->arg.value.s);
        }
        break;
    case C8_CMD_SAVEFLAGS:
        if (c8_save_flags(c8, cmd->arg.value.s)) {
            printf("Failed to save flags to %s\n", cmd->arg.value.s);
        }
        break;
    default:
        printf("Invalid command\n");
        break;
    }

    return 0;
}

/**
 * @brief Save flag registers to file.
 *
 * @param c8 `C8` to grab flag registers from
 * @param path path to save to

 * @return 0 on success, C8_IO_EXCEPTION on failure
 */
C8_STATIC int c8_save_flags(const C8* c8, const char* path) {
    FILE* f = fopen(path, "wb");
    if (!f) {
        printf("Invalid file\n");
        return C8_IO_EXCEPTION;
    }

    if (fwrite(&c8->R, 1, 8, f) != 8) {
        printf("Failed to write to file\n");
        fclose(f);
        return C8_IO_EXCEPTION;
    }

    fclose(f);
    return 0;
}

/**
 * @brief Save `C8` to file.
 *
 * The file starts with `C8_STATE_MAGIC` and a 2 byte `C8_STATE_VERSION`,
 * followed by the fields in the order they are written below. All integers are
 * unsigned and little-endian. Increase `C8_STATE_VERSION` when changing this.
 *
 * An invalid state is not saved, since it could not be loaded again.
 *
 * @param c8 `C8` to save
 * @param path path to save to
 *
 * @return 0 on success, C8_IO_EXCEPTION or C8_INVALID_STATE_EXCEPTION on failure
 */
C8_STATIC int c8_save_state(const C8* c8, const char* path) {
    int   ret;
    FILE* f;

    if ((ret = c8_validate(c8)) != 0) {
        return ret;
    }

    f = fopen(path, "wb");
    if (!f) {
        printf("Invalid file\n");
        return C8_IO_EXCEPTION;
    }

    fputs(C8_STATE_MAGIC, f);
    c8_write_int(f, C8_STATE_VERSION, 2);

    for (int i = 0; i < C8_MEMSIZE; i++) {
        c8_write_int(f, c8->mem[i], 1);
    }
    for (int i = 0; i < 8; i++) {
        c8_write_int(f, c8->R[i], 1);
    }
    for (int i = 0; i < 16; i++) {
        c8_write_int(f, c8->V[i], 1);
    }
    for (int i = 0; i < C8_STACK_SIZE; i++) {
        c8_write_int(f, c8->stack[i], 2);
    }
    c8_write_int(f, c8->sp, 1);
    c8_write_int(f, c8->dt, 1);
    c8_write_int(f, c8->st, 1);
    c8_write_int(f, c8->pc, 2);
    c8_write_int(f, c8->I, 2);
    c8_write_int(f, c8->VK, 1);
    c8_write_int(f, c8->tickSpeed, 4);
    c8_write_int(f, c8->waitingForKey, 1);
    c8_write_int(f, c8->waitingForDraw, 1);
    c8_write_int(f, c8->mode, 1);
    c8_write_int(f, c8->flags & C8_QUIRK_FLAGS, 1);
    for (int i = 0; i < 2; i++) {
        c8_write_int(f, c8->fonts[i], 1);
    }
    for (int i = 0; i < 2; i++) {
        c8_write_int(f, c8->colors[i], 3);
    }
    for (int i = 0; i < C8_MEMSIZE; i++) {
        c8_write_int(f, c8->breakpoints[i], 1);
    }
    c8_write_int(f, c8->display.mode, 1);
    for (int i = 0; i < C8_HIGH_DISPLAY_WIDTH * C8_HIGH_DISPLAY_HEIGHT; i++) {
        c8_write_int(f, c8->display.p[i], 1);
    }

    ret = ferror(f);
    if (fclose(f) || ret) {
        printf("Failed to write to file\n");
        return C8_IO_EXCEPTION;
    }
    return 0;
}

/**
 * @brief Set the value at `cmd->arg.type` to `cmd->setValue`
 *
 * This assumes the arguments are correctly formatted (e.g. no `ARG_V` type
 * without a value). If `cmd->setValue` does not fit in the attribute, nothing is
 * changed. `quirks` replaces all quirks that are currently enabled.
 *
 * @param c8 the current CHIP-8 state
 * @param cmd the command structure
 * @return 0 on success, nonzero on failure
 */
C8_STATIC int c8_set_value(C8* c8, const C8_Command* cmd) {
    int flags = c8->flags;
    int max   = c8_max_value(cmd->arg.type);

    if (max != -1 && (cmd->setValue < 0 || cmd->setValue > max)) {
        printf("Value out of range ($0-$%X)\n", max);
        return 1;
    }

    switch (cmd->arg.type) {
    case C8_ARG_NONE:
        return 1;
    case C8_ARG_ADDR:
        c8->mem[cmd->arg.value.i] = cmd->setValue;
        return 0;
    case C8_ARG_DT:
        c8->dt = cmd->setValue;
        return 0;
    case C8_ARG_I:
        c8->I = cmd->setValue;
        return 0;
    case C8_ARG_PC:
        c8->pc = cmd->setValue;
        return 0;
    case C8_ARG_SP:
        c8->sp = cmd->setValue;
        return 0;
    case C8_ARG_ST:
        c8_update_sound(c8->st, cmd->setValue);
        c8->st = cmd->setValue;
        return 0;
    case C8_ARG_V:
        c8->V[cmd->arg.value.i] = cmd->setValue;
        return 0;
    case C8_ARG_R:
        c8->R[cmd->arg.value.i] = cmd->setValue;
        return 0;
    case C8_ARG_VK:
        c8->VK = cmd->setValue;
        return 0;
    case C8_ARG_BG:
        c8->colors[0] = cmd->setValue;
        return 0;
    case C8_ARG_FG:
        c8->colors[1] = cmd->setValue;
        return 0;
    case C8_ARG_QUIRKS:
        c8->flags &= ~C8_QUIRK_FLAGS;
        if (strcmp(cmd->arg.value.s, "none") && c8_load_quirks(c8, cmd->arg.value.s)) {
            c8->flags = flags;
            return 1;
        }
        return 0;
    case C8_ARG_BFONT:
        return c8_set_big_font(c8, cmd->arg.value.s);
    case C8_ARG_SFONT:
        return c8_set_small_font(c8, cmd->arg.value.s);
    default:
        printf("Invalid argument\n");
        return 1;
    }
}

/**
 * @brief Start or stop the sound for a change of the sound timer.
 *
 * The sound plays while the timer is not zero, so nothing happens if both values
 * are zero or both are not.
 *
 * @param from current value of the sound timer
 * @param to new value of the sound timer
 */
C8_STATIC void c8_update_sound(int from, int to) {
    if (from == 0 && to > 0) {
        c8_sound_play();
    } else if (from > 0 && to == 0) {
        c8_sound_stop();
    }
}

/**
 * @brief Write a little-endian unsigned integer to a file.
 *
 * Errors are not reported here. Check `ferror` after writing.
 *
 * @param f file to write to
 * @param value integer to write
 * @param size size of the integer in bytes (1-4)
 */
C8_STATIC void c8_write_int(FILE* f, int value, int size) {
    for (int i = 0; i < size; i++) {
        putc(((uint32_t) value >> (8 * i)) & 0xFF, f);
    }
}
