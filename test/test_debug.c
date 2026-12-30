#include "test_debug.h"
#include "util.c"

char        buf[DEBUG_BUFFER_LENGTH];
C8_Command  cmd;
C8          c8;

static void write_file(const char* path, const uint8_t* data, int size) {
    FILE* f = fopen(path, "wb");
    TEST_ASSERT_NOT_NULL(f);
    TEST_ASSERT_EQUAL_INT(size, fwrite(data, 1, size, f));
    fclose(f);
}

void setUp(void) {
    memset(buf, 0, DEBUG_BUFFER_LENGTH);
    memset(&cmd, 0, sizeof(C8_Command));
    memset(&c8, 0, sizeof(C8));
    c8.pc        = 0x200;
    c8.tickSpeed = 1;
}

void tearDown(void) {}

void test_c8_debug_repl_WhereCommandIsTooLong(void) {
    char repl[1024];
    int  size = sprintf(repl, "%0640dnext\nquit\n", 0);
    write_file("repl.txt", (uint8_t*) repl, size);

    // The end of the long line must not be used as a command
    TEST_ASSERT_NOT_NULL(freopen("repl.txt", "r", stdin));
    TEST_ASSERT_EQUAL_INT(C8_DEBUG_QUIT, c8_debug_repl(&c8));
    remove("repl.txt");
}

void test_c8_has_breakpoint_WhereBreakpointExists(void) {
    c8.breakpoints[0x200] = 1;
    TEST_ASSERT_EQUAL_INT(1, c8_has_breakpoint(&c8, 0x200));
}

void test_c8_has_breakpoint_WhereBreakpointDoesNotExist(void) {
    c8.breakpoints[0x200] = 0;
    TEST_ASSERT_EQUAL_INT(0, c8_has_breakpoint(&c8, 0x200));
}

void test_c8_has_breakpoint_WherePCIsOutOfBounds(void) {
    memset(c8.colors, 0xFF, sizeof(c8.colors)); // First field after breakpoints
    TEST_ASSERT_EQUAL_INT(0, c8_has_breakpoint(&c8, C8_MEMSIZE));
}

void test_c8_get_command_WhereCommandIsBreak(void) {
    TEST_COMMAND("break", C8_CMD_ADD_BREAKPOINT, C8_ARG_NONE);
}

void test_c8_get_command_WhereCommandIsRMBreak(void) {
    TEST_COMMAND("rmbreak", C8_CMD_RM_BREAKPOINT, C8_ARG_NONE);
}

void test_c8_get_command_WhereCommandIsContinue(void) {
    TEST_COMMAND("continue", C8_CMD_CONTINUE, C8_ARG_NONE);
}

void test_c8_get_command_WhereCommandIsNext(void) {
    TEST_COMMAND("next", C8_CMD_NEXT, C8_ARG_NONE);
}

void test_c8_get_command_WhereCommandIsSet(void) {
    TEST_COMMAND("set PC 0x200", C8_CMD_SET, C8_ARG_PC);
    TEST_ASSERT_EQUAL_INT(0x200, cmd.setValue);
}

void test_c8_get_command_WhereCommandIsSet_WhereArgIsAddr(void) {
    int addr  = 0x20;
    int value = 0x12;

    TEST_COMMAND("set $20 0x12", C8_CMD_SET, C8_ARG_ADDR);
    TEST_ASSERT_EQUAL_INT(addr, cmd.arg.value.i);
    TEST_ASSERT_EQUAL_INT(value, cmd.setValue);
}

void test_c8_get_command_WhereCommandIsLoad(void) {
    TEST_COMMAND("load /path/to/file", C8_CMD_LOAD, C8_ARG_FILE);
    TEST_ASSERT_EQUAL_STRING("/path/to/file", cmd.arg.value.s);
}

void test_c8_get_command_WhereCommandIsSave(void) {
    TEST_COMMAND("save /path/to/file", C8_CMD_SAVE, C8_ARG_FILE);
    TEST_ASSERT_EQUAL_STRING("/path/to/file", cmd.arg.value.s);
}

void test_c8_get_command_WhereCommandIsLoadFlags(void) {
    TEST_COMMAND("loadflags /path/to/flags", C8_CMD_LOADFLAGS, C8_ARG_FILE);
    TEST_ASSERT_EQUAL_STRING("/path/to/flags", cmd.arg.value.s);
}

void test_c8_get_command_WhereCommandIsSaveFlags(void) {
    TEST_COMMAND("saveflags /path/to/flags", C8_CMD_SAVEFLAGS, C8_ARG_FILE);
    TEST_ASSERT_EQUAL_STRING("/path/to/flags", cmd.arg.value.s);
}

void test_c8_get_command_WhereCommandIsPrint_WithArgument(void) {
    TEST_COMMAND("print PC", C8_CMD_PRINT, C8_ARG_PC);
}

void test_c8_get_command_WhereCommandIsPrint_WithNoArguments(void) {
    TEST_COMMAND("print", C8_CMD_PRINT, C8_ARG_NONE);
}

void test_c8_get_command_WhereCommandIsHelp(void) {
    TEST_COMMAND("help", C8_CMD_HELP, C8_ARG_NONE);
}

void test_c8_get_command_WhereCommandIsQuit(void) {
    TEST_COMMAND("quit", C8_CMD_QUIT, C8_ARG_NONE);
}

void test_c8_get_command_WhereCommandIsInvalid(void) {
    const char* s = "invalid";
    strcpy(buf, s);
    TEST_ASSERT_NOT_EQUAL_INT(0, c8_get_command(&cmd, buf));
    TEST_ASSERT_EQUAL_INT(C8_CMD_NONE, cmd.id);
    TEST_ASSERT_EQUAL_INT(C8_ARG_NONE, cmd.arg.type);
}

void test_c8_get_command_WhereCommandIsBreak_WithArgument(void) {
    const char* args[] = { "$300", "0x300", "x300", "0b1100000000", "768" };
    for (int i = 0; i < 5; i++) {
        sprintf(buf, "break %s", args[i]);
        TEST_ASSERT_EQUAL_INT(0, c8_get_command(&cmd, buf));
        TEST_ASSERT_EQUAL_INT(C8_CMD_ADD_BREAKPOINT, cmd.id);
        TEST_ASSERT_EQUAL_INT(C8_ARG_ADDR, cmd.arg.type);
        TEST_ASSERT_EQUAL_INT(0x300, cmd.arg.value.i);
    }

    TEST_COMMAND("rmbreak $0", C8_CMD_RM_BREAKPOINT, C8_ARG_ADDR);
    TEST_ASSERT_EQUAL_INT(0, cmd.arg.value.i);
    TEST_COMMAND("break $FFF", C8_CMD_ADD_BREAKPOINT, C8_ARG_ADDR);
    TEST_ASSERT_EQUAL_INT(0xFFF, cmd.arg.value.i);
}

void test_c8_get_command_WhereCommandIsPrint_WhereArgIsRegister(void) {
    TEST_COMMAND("print VK", C8_CMD_PRINT, C8_ARG_VK);
    TEST_COMMAND("print K", C8_CMD_PRINT, C8_ARG_VK);
    TEST_COMMAND("print V", C8_CMD_PRINT, C8_ARG_V);
    TEST_ASSERT_EQUAL_INT(-1, cmd.arg.value.i);
    TEST_COMMAND("print Vf", C8_CMD_PRINT, C8_ARG_V);
    TEST_ASSERT_EQUAL_INT(0xF, cmd.arg.value.i);
    TEST_COMMAND("print R", C8_CMD_PRINT, C8_ARG_R);
    TEST_ASSERT_EQUAL_INT(-1, cmd.arg.value.i);
    TEST_COMMAND("print R7", C8_CMD_PRINT, C8_ARG_R);
    TEST_ASSERT_EQUAL_INT(7, cmd.arg.value.i);
}

void test_c8_get_command_WhereCommandHasExtraWhitespace(void) {
    TEST_COMMAND("  set \t PC   0x200  ", C8_CMD_SET, C8_ARG_PC);
    TEST_ASSERT_EQUAL_INT(0x200, cmd.setValue);
    TEST_COMMAND("print ", C8_CMD_PRINT, C8_ARG_NONE);
}

void test_c8_get_command_WhereCommandIsBlank(void) {
    // Contents after the end of the string must not be used
    memcpy(buf, "\0next", 6);
    TEST_ASSERT_NOT_EQUAL_INT(0, c8_get_command(&cmd, buf));
    memcpy(buf, "  \0next", 8);
    TEST_ASSERT_NOT_EQUAL_INT(0, c8_get_command(&cmd, buf));
}

void test_c8_get_command_WhereArgumentIsInvalid(void) {
    const char* cmds[] = {
        "save",
        "load",
        "saveflags",
        "loadflags ",
        "break $1000",
        "break $FFFF",
        "break foo",
        "break 300x",
        "break $",
        "break 0x",
        "break -1",
        "break $-1",
        "break 0b12",
        "break PC",
        "break $200 $300",
        "break $$200",
        "rmbreak $1000",
        "rmbreak foo",
        "print $1000",
        "print foo",
        "print VG",
        "print V10",
        "print R8",
        "print PC SP",
        "set",
        "set PC",
        "set V 5",
        "set R 5",
        "set R9 5",
        "set VG 5",
        "set stack 5",
        "set $1000 5",
        "set PC foo",
        "set PC 5x",
        "set PC -1",
        "set V0 V1",
        "set PC 5 6",
        "set BG 0xFFFFFFFFFF",
        "next 5",
        "quit foo",
    };
    for (size_t i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++) {
        strcpy(buf, cmds[i]);
        TEST_ASSERT_NOT_EQUAL_INT_MESSAGE(0, c8_get_command(&cmd, buf), cmds[i]);
    }
}

void test_c8_load_file_arg(void) {
    C8_Command cmd;
    char       arg[16] = "my_state.bin";
    TEST_ASSERT_EQUAL_INT(0, c8_load_file_arg(&cmd, arg));
    TEST_ASSERT_EQUAL_STRING("my_state.bin", cmd.arg.value.s);
    TEST_ASSERT_EQUAL_INT(C8_ARG_FILE, cmd.arg.type);
}

void test_c8_load_flags(void) {
    TEST_ASSERT_EQUAL_INT(0, c8_load_flags(&c8, get_path("flags.bin")));
    for (int i = 0; i < 8; i++) {
        TEST_ASSERT_EQUAL_INT(i, c8.R[i]);
    }
}

void test_c8_load_flags_WhereFileIsTooShort(void) {
    const uint8_t flags[4] = { 1, 2, 3, 4 };
    write_file("short_flags.bin", flags, 4);
    TEST_ASSERT_EQUAL_INT(C8_IO_EXCEPTION, c8_load_flags(&c8, "short_flags.bin"));
    TEST_ASSERT_EQUAL_INT(0, c8.R[0]);
    remove("short_flags.bin");
}

void test_c8_load_state(void) {
    int result = c8_load_state(&c8, get_path("state.bin"));
    TEST_ASSERT_EQUAL_INT(0, result);

    result = c8_load_state(&c8, get_path("flags.bin"));
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, result);

    result = c8_load_state(&c8, "non_existent.bin");
    TEST_ASSERT_EQUAL_INT(C8_IO_EXCEPTION, result);
}

void test_c8_load_state_WhereFileIsValid(void) {
    c8.running = 1;
    c8.key[3]  = 1;
    c8.flags   = C8_FLAG_DEBUG | C8_FLAG_QUIRK_MEMORY;

    TEST_ASSERT_EQUAL_INT(0, c8_load_state(&c8, get_path("state.bin")));

    // These values are the ones in state.bin
    TEST_ASSERT_EQUAL_INT(0x12, c8.mem[0x200]);
    TEST_ASSERT_EQUAL_INT(0x34, c8.mem[0xFFF]);
    for (int i = 0; i < 8; i++) {
        TEST_ASSERT_EQUAL_INT(i, c8.R[i]);
    }
    for (int i = 0; i < 16; i++) {
        TEST_ASSERT_EQUAL_INT(i * 0x11, c8.V[i]);
        TEST_ASSERT_EQUAL_INT(0x200 + 2 * i, c8.stack[i]);
    }
    TEST_ASSERT_EQUAL_INT(2, c8.sp);
    TEST_ASSERT_EQUAL_INT(3, c8.dt);
    TEST_ASSERT_EQUAL_INT(4, c8.st);
    TEST_ASSERT_EQUAL_INT(0x246, c8.pc);
    TEST_ASSERT_EQUAL_INT(0x345, c8.I);
    TEST_ASSERT_EQUAL_INT(5, c8.VK);
    TEST_ASSERT_EQUAL_INT(1000, c8.tickSpeed);
    TEST_ASSERT_EQUAL_INT(1, c8.waitingForKey);
    TEST_ASSERT_EQUAL_INT(0, c8.waitingForDraw);
    TEST_ASSERT_EQUAL_INT(C8_MODE_SCHIP, c8.mode);
    TEST_ASSERT_EQUAL_INT(C8_SMALLFONT_FISH, c8.fonts[0]);
    TEST_ASSERT_EQUAL_INT(C8_BIGFONT_SCHIP, c8.fonts[1]);
    TEST_ASSERT_EQUAL_INT(0xABCDEF, c8.colors[0]);
    TEST_ASSERT_EQUAL_INT(0x123456, c8.colors[1]);
    TEST_ASSERT_EQUAL_INT(1, c8.breakpoints[0x200]);
    TEST_ASSERT_EQUAL_INT(0, c8.breakpoints[0x201]);
    TEST_ASSERT_EQUAL_INT(C8_DISPLAYMODE_HIGH, c8.display.mode);
    TEST_ASSERT_EQUAL_INT(0, c8.display.p[0]);
    TEST_ASSERT_EQUAL_INT(1, c8.display.p[C8_HIGH_DISPLAY_WIDTH * C8_HIGH_DISPLAY_HEIGHT - 1]);

    // These are not loaded, except for the quirks
    TEST_ASSERT_EQUAL_INT(1, c8.running);
    TEST_ASSERT_EQUAL_INT(1, c8.key[3]);
    TEST_ASSERT_EQUAL_INT(C8_FLAG_DEBUG | C8_FLAG_QUIRK_VF_RESET | C8_FLAG_QUIRK_VBLANK, c8.flags);
}

void test_c8_load_state_WhereFileIsInvalid(void) {
    static uint8_t state[32768];
    static C8      before;
    // Offsets in the state file
    const int magic = 0, version = 4, sp = 4158, pc = 4161, I = 4163, VK = 4165, tickSpeed = 4166,
              mode = 4172, font = 4174;
    const int offsets[] = { magic, version, sp, pc + 1, I + 1, VK, tickSpeed + 3, mode, font };

    FILE*     f         = fopen(get_path("state.bin"), "rb");
    TEST_ASSERT_NOT_NULL(f);
    int size = fread(state, 1, sizeof(state), f);
    fclose(f);

    c8.V[3] = 123;
    before  = c8;

    for (int i = 0; i < (int) (sizeof(offsets) / sizeof(offsets[0])); i++) {
        uint8_t old       = state[offsets[i]];
        state[offsets[i]] = 0xFF;
        write_file("bad_state.bin", state, size);
        state[offsets[i]] = old;

        TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_load_state(&c8, "bad_state.bin"));
        TEST_ASSERT_EQUAL_MEMORY(&before, &c8, sizeof(C8));
    }

    // Too short, too long
    write_file("bad_state.bin", state, size - 1);
    TEST_ASSERT_EQUAL_INT(C8_IO_EXCEPTION, c8_load_state(&c8, "bad_state.bin"));
    write_file("bad_state.bin", state, size + 1);
    TEST_ASSERT_EQUAL_INT(C8_IO_EXCEPTION, c8_load_state(&c8, "bad_state.bin"));
    TEST_ASSERT_EQUAL_MEMORY(&before, &c8, sizeof(C8));

    remove("bad_state.bin");
}

void test_c8_parse_arg_WhereCommandIsLoadSave(void) {
    sprintf(buf, "state.bin");
    cmd.id = C8_CMD_LOAD;
    TEST_ASSERT_EQUAL_INT(0, c8_parse_arg(&cmd, buf));
    TEST_ASSERT_EQUAL_INT(C8_ARG_FILE, cmd.arg.type);
    TEST_ASSERT_EQUAL_STRING("state.bin", cmd.arg.value.s);

    cmd.id = C8_CMD_SAVE;
    TEST_ASSERT_EQUAL_INT(0, c8_parse_arg(&cmd, buf));
    TEST_ASSERT_EQUAL_INT(C8_ARG_FILE, cmd.arg.type);
    TEST_ASSERT_EQUAL_STRING("state.bin", cmd.arg.value.s);

    cmd.id = C8_CMD_LOADFLAGS;
    TEST_ASSERT_EQUAL_INT(0, c8_parse_arg(&cmd, buf));
    TEST_ASSERT_EQUAL_INT(C8_ARG_FILE, cmd.arg.type);
    TEST_ASSERT_EQUAL_STRING("state.bin", cmd.arg.value.s);

    cmd.id = C8_CMD_SAVEFLAGS;
    TEST_ASSERT_EQUAL_INT(0, c8_parse_arg(&cmd, buf));
    TEST_ASSERT_EQUAL_INT(C8_ARG_FILE, cmd.arg.type);
    TEST_ASSERT_EQUAL_STRING("state.bin", cmd.arg.value.s);
}

void test_c8_parse_arg_WhereCommandIsSet_WhereArgIsAddress(void) {
    sprintf(buf, "$200 5");
    cmd.id = C8_CMD_SET;
    TEST_ASSERT_EQUAL_INT(0, c8_parse_arg(&cmd, buf));
    TEST_ASSERT_EQUAL_INT(C8_ARG_ADDR, cmd.arg.type);
    TEST_ASSERT_EQUAL_INT(0x200, cmd.arg.value.i);
    TEST_ASSERT_EQUAL_INT(5, cmd.setValue);
}

void test_c8_parse_arg_WhereCommandIsSet_WhereArgIsOther(void) {
    sprintf(buf, "VF 5");
    cmd.id = C8_CMD_SET;
    TEST_ASSERT_EQUAL_INT(0, c8_parse_arg(&cmd, buf));
    TEST_ASSERT_EQUAL_INT(C8_ARG_V, cmd.arg.type);
    TEST_ASSERT_EQUAL_INT(0xF, cmd.arg.value.i);
    TEST_ASSERT_EQUAL_INT(5, cmd.setValue);
}

void test_c8_parse_arg_WhereCommandIsSet_WhereArgIsInvalid(void) {
    sprintf(buf, "foo 5");
    cmd.id = C8_CMD_SET;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_PARAMETER_EXCEPTION, c8_parse_arg(&cmd, buf));
    TEST_ASSERT_EQUAL_INT(C8_ARG_NONE, cmd.arg.type);
}

void test_c8_run_command_WhereCommandIsAddBreakpoint_WithNoArgument(void) {
    cmd.id       = C8_CMD_ADD_BREAKPOINT;
    cmd.arg.type = C8_ARG_NONE;

    TEST_ASSERT_EQUAL_INT(0, c8_run_command(&c8, &cmd));
    TEST_ASSERT_EQUAL_INT(1, c8.breakpoints[0x200]);
}

void test_c8_run_command_WhereCommandIsAddBreakpoint_WithArgument(void) {
    int addr        = 0x246;
    cmd.id          = C8_CMD_ADD_BREAKPOINT;
    cmd.arg.type    = C8_ARG_ADDR;
    cmd.arg.value.i = addr;

    TEST_ASSERT_EQUAL_INT(0, c8_run_command(&c8, &cmd));
    TEST_ASSERT_EQUAL_INT(1, c8.breakpoints[addr]);
}

void test_c8_run_command_WhereCommandIsAddBreakpoint_WherePCIsOutOfBounds(void) {
    c8.pc        = C8_MEMSIZE;
    cmd.id       = C8_CMD_ADD_BREAKPOINT;
    cmd.arg.type = C8_ARG_NONE;

    TEST_ASSERT_EQUAL_INT(0, c8_run_command(&c8, &cmd));
    TEST_ASSERT_EQUAL_INT(0, c8.colors[0]);
}

void test_c8_run_command_WhereCommandIsRMBreakpoint_WithNoArgument(void) {
    c8.breakpoints[c8.pc] = 1;
    cmd.id                = C8_CMD_RM_BREAKPOINT;
    cmd.arg.type          = C8_ARG_NONE;

    TEST_ASSERT_EQUAL_INT(0, c8_run_command(&c8, &cmd));
    TEST_ASSERT_EQUAL_INT(0, c8.breakpoints[c8.pc]);
}

void test_c8_run_command_WhereCommandIsRMBreakpoint_WithArgument(void) {
    int addr             = 0x123;
    c8.breakpoints[addr] = 1;
    cmd.id               = C8_CMD_RM_BREAKPOINT;
    cmd.arg.type         = C8_ARG_ADDR;
    cmd.arg.value.i      = addr;

    TEST_ASSERT_EQUAL_INT(0, c8_run_command(&c8, &cmd));
    TEST_ASSERT_EQUAL_INT(0, c8.breakpoints[addr]);
}

void test_c8_run_command_WhereCommandIsContinue(void) {
    cmd.id = C8_CMD_CONTINUE;

    TEST_ASSERT_EQUAL_INT(C8_DEBUG_CONTINUE, c8_run_command(&c8, &cmd));
}

void test_c8_run_command_WhereCommandIsNext(void) {
    cmd.id = C8_CMD_NEXT;

    TEST_ASSERT_EQUAL_INT(C8_DEBUG_STEP, c8_run_command(&c8, &cmd));
}

void test_c8_run_command_WhereCommandIsQuit(void) {
    cmd.id = C8_CMD_QUIT;

    TEST_ASSERT_EQUAL_INT(C8_DEBUG_QUIT, c8_run_command(&c8, &cmd));
}

void test_c8_run_command_WhereCommandIsSet_WhereArgIsPC(void) {
    cmd.id       = C8_CMD_SET;
    cmd.arg.type = C8_ARG_PC;
    cmd.setValue = 0x300;

    TEST_ASSERT_EQUAL_INT(0, c8_run_command(&c8, &cmd));
    TEST_ASSERT_EQUAL_INT(0x300, c8.pc);
}

void test_c8_run_command_WhereCommandIsSet_WhereArgIsADDR(void) {
    int addr        = 0x10;
    int value       = 0x23;
    cmd.id          = C8_CMD_SET;
    cmd.arg.type    = C8_ARG_ADDR;
    cmd.arg.value.i = addr;
    cmd.setValue    = value;

    TEST_ASSERT_EQUAL_INT(0, c8_run_command(&c8, &cmd));
    TEST_ASSERT_EQUAL_INT(value, c8.mem[addr]);
}

void test_c8_save_flags_WhereOutputFileIsValid(void) {
    for (int i = 0; i < 8; i++) {
        c8.R[i] = i;
    }

    int result = c8_save_flags(&c8, "my_flags.bin");
    TEST_ASSERT_EQUAL_INT(0, result);

    // Verify the flags were saved correctly
    uint8_t flags[8];
    FILE*   fp = fopen("my_flags.bin", "rb");
    TEST_ASSERT_NOT_NULL(fp);
    fread(flags, sizeof(uint8_t), 8, fp);
    fclose(fp);
    for (int i = 0; i < 8; i++) {
        TEST_ASSERT_EQUAL_INT(c8.R[i], flags[i]);
    }
}

void test_c8_save_flags_WhereOutputFileIsInvalid(void) {
    int result = c8_save_flags(&c8, "");
    TEST_ASSERT_EQUAL_INT(C8_IO_EXCEPTION, result);

    result = c8_save_flags(&c8, "non_existent/flags.bin");
    TEST_ASSERT_EQUAL_INT(C8_IO_EXCEPTION, result);
}

void test_c8_save_state_WhereOutputFileIsValid(void) {
    int result = c8_save_state(&c8, "my_state.bin");
    TEST_ASSERT_EQUAL_INT(0, result);

    // Verify the state was saved correctly
    // draw is set to 1 in c8_load_state to force display update,
    // so we don't need to check it here
    C8 loaded_c8;
    memset(&loaded_c8, 0, sizeof(C8));
    result = c8_load_state(&loaded_c8, "my_state.bin");
    TEST_ASSERT_EQUAL_INT(0, result);

    for (int i = 0; i < C8_MEMSIZE; i++) {
        TEST_ASSERT_EQUAL_INT(c8.mem[i], loaded_c8.mem[i]);
        TEST_ASSERT_EQUAL_INT(c8.breakpoints[i], loaded_c8.breakpoints[i]);
    }

    for (int i = 0; i < 16; i++) {
        TEST_ASSERT_EQUAL_INT(c8.V[i], loaded_c8.V[i]);
    }

    for (int i = 0; i < 18; i++) {
        TEST_ASSERT_EQUAL_INT(c8.key[i], loaded_c8.key[i]);
    }

    for (int i = 0; i < 8; i++) {
        TEST_ASSERT_EQUAL_INT(c8.R[i], loaded_c8.R[i]);
    }

    TEST_ASSERT_EQUAL_INT(c8.colors[0], loaded_c8.colors[0]);
    TEST_ASSERT_EQUAL_INT(c8.colors[1], loaded_c8.colors[1]);
    TEST_ASSERT_EQUAL_INT(c8.tickSpeed, loaded_c8.tickSpeed);

    TEST_ASSERT_EQUAL_INT(c8.display.mode, loaded_c8.display.mode);
    for (int i = 0; i < C8_HIGH_DISPLAY_WIDTH * C8_HIGH_DISPLAY_HEIGHT; i++) {
        TEST_ASSERT_EQUAL_INT(c8.display.p[i], loaded_c8.display.p[i]);
    }

    TEST_ASSERT_EQUAL_INT(c8.flags, loaded_c8.flags);
    TEST_ASSERT_EQUAL_INT(c8.waitingForKey, loaded_c8.waitingForKey);
    TEST_ASSERT_EQUAL_INT(c8.running, loaded_c8.running);
    TEST_ASSERT_EQUAL_INT(c8.pc, loaded_c8.pc);
    TEST_ASSERT_EQUAL_INT(c8.I, loaded_c8.I);
    TEST_ASSERT_EQUAL_INT(c8.sp, loaded_c8.sp);
    TEST_ASSERT_EQUAL_INT(c8.dt, loaded_c8.dt);
    TEST_ASSERT_EQUAL_INT(c8.st, loaded_c8.st);
    TEST_ASSERT_EQUAL_INT(c8.VK, loaded_c8.VK);
}

void test_c8_save_state_WhereStateIsInvalid(void) {
    c8.I = 0x1000;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_save_state(&c8, "my_state.bin"));
}

void test_c8_save_state_WhereOutputFileIsInvalid(void) {
    int result = c8_save_state(&c8, "");
    TEST_ASSERT_EQUAL_INT(C8_IO_EXCEPTION, result);

    result = c8_save_state(&c8, "non_existent/state.bin");
    TEST_ASSERT_EQUAL_INT(C8_IO_EXCEPTION, result);
}

void test_c8_set_value_WhereValueIsAddr(void) {
    cmd.id          = C8_CMD_SET;
    cmd.arg.type    = C8_ARG_ADDR;
    cmd.arg.value.i = 0x200;
    cmd.setValue    = 123;

    c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(123, c8.mem[0x200]);
}

void test_c8_set_value_WhereValueIsInternalRegister(void) {
    cmd.id       = C8_CMD_SET;
    cmd.setValue = 123;

    cmd.arg.type = C8_ARG_PC;
    int result   = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(123, c8.pc);

    cmd.arg.type = C8_ARG_DT;
    result       = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(123, c8.dt);

    cmd.arg.type = C8_ARG_ST;
    result       = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(123, c8.st);

    cmd.arg.type = C8_ARG_I;
    result       = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(123, c8.I);

    cmd.arg.type = C8_ARG_VK;
    cmd.setValue = 1;
    result       = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(1, c8.VK);
}

void test_c8_set_value_WhereValueIsVRegister(void) {
    cmd.id          = C8_CMD_SET;
    cmd.arg.type    = C8_ARG_V;
    cmd.arg.value.i = 1;
    cmd.setValue    = 123;

    int result      = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(123, c8.V[1]);
}

void test_c8_set_value_WhereValueIsRRegister(void) {
    cmd.id          = C8_CMD_SET;
    cmd.arg.type    = C8_ARG_R;
    cmd.arg.value.i = 1;
    cmd.setValue    = 123;

    int result      = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(123, c8.R[1]);
}

void test_c8_set_value_WhereValueIsColor(void) {
    cmd.id       = C8_CMD_SET;
    cmd.arg.type = C8_ARG_BG;
    cmd.setValue = 123;

    int result   = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(123, c8.colors[0]);

    cmd.arg.type = C8_ARG_FG;
    cmd.setValue = 456;

    result       = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(456, c8.colors[1]);
}

void test_c8_set_value_WhereValueIsQuirks(void) {
    cmd.id          = C8_CMD_SET;
    cmd.arg.type    = C8_ARG_QUIRKS;
    cmd.arg.value.s = "jcs";

    int result      = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(C8_FLAG_QUIRK_JUMPING | C8_FLAG_QUIRK_CLIPPING | C8_FLAG_QUIRK_SHIFTING,
                          c8.flags);

    // Quirks are not changed if any are invalid
    cmd.arg.value.s = "vx";

    result          = c8_set_value(&c8, &cmd);
    TEST_ASSERT_NOT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(C8_FLAG_QUIRK_JUMPING | C8_FLAG_QUIRK_CLIPPING | C8_FLAG_QUIRK_SHIFTING,
                          c8.flags);

    // Previous quirks are replaced, but other flags are not
    c8.flags |= C8_FLAG_DEBUG;
    cmd.arg.value.s = "jr";

    result          = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(C8_FLAG_DEBUG | C8_FLAG_QUIRK_JUMPING | C8_FLAG_QUIRK_VBLANK, c8.flags);

    cmd.arg.value.s = "none";

    result          = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);
    TEST_ASSERT_EQUAL_INT(C8_FLAG_DEBUG, c8.flags);
}

void test_c8_set_value_WhereValueIsOutOfRange(void) {
    const struct {
        C8_ArgIdentifier type;
        int              max;
    } args[] = {
        { C8_ARG_SP, 16 },   { C8_ARG_DT, 0xFF }, { C8_ARG_ST, 0xFF },     { C8_ARG_PC, 0xFFE },
        { C8_ARG_I, 0xFFF }, { C8_ARG_VK, 0xF },  { C8_ARG_BG, 0xFFFFFF }, { C8_ARG_FG, 0xFFFFFF },
        { C8_ARG_V, 0xFF },  { C8_ARG_R, 0xFF },  { C8_ARG_ADDR, 0xFF },
    };
    C8 before       = c8;

    cmd.id          = C8_CMD_SET;
    cmd.arg.value.i = 0;
    for (size_t i = 0; i < sizeof(args) / sizeof(args[0]); i++) {
        cmd.arg.type = args[i].type;

        cmd.setValue = args[i].max + 1;
        TEST_ASSERT_NOT_EQUAL_INT(0, c8_set_value(&c8, &cmd));
        cmd.setValue = -1;
        TEST_ASSERT_NOT_EQUAL_INT(0, c8_set_value(&c8, &cmd));
        TEST_ASSERT_EQUAL_MEMORY(&before, &c8, sizeof(C8));

        cmd.setValue = args[i].max;
        TEST_ASSERT_EQUAL_INT(0, c8_set_value(&c8, &cmd));
        c8 = before;
    }
}

void test_c8_set_value_WhereValueIsBFont(void) {
    cmd.id          = C8_CMD_SET;
    cmd.arg.type    = C8_ARG_BFONT;
    cmd.arg.value.s = "fish";

    int result      = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);

    for (int i = 0; i < 160; i++) {
        TEST_ASSERT_EQUAL_INT(c8_bigFonts[C8_BIGFONT_FISH][i], c8.mem[C8_HIGH_FONT_START + i]);
    }
}

void test_c8_set_value_WhereValueIsSFont(void) {
    cmd.id          = C8_CMD_SET;
    cmd.arg.type    = C8_ARG_SFONT;
    cmd.arg.value.s = "fish";

    int result      = c8_set_value(&c8, &cmd);
    TEST_ASSERT_EQUAL_INT(0, result);

    for (int i = 0; i < 80; i++) {
        TEST_ASSERT_EQUAL_INT(c8_smallFonts[C8_SMALLFONT_FISH][i], c8.mem[C8_FONT_START + i]);
    }
}

void test_c8_set_value_WhereValueIsInvalid(void) {
    cmd.arg.type = C8_ARG_NONE;
    TEST_ASSERT_NOT_EQUAL_INT(0, c8_set_value(&c8, &cmd));
}

void test_c8_validate_WhereValuesAreAtLimit(void) {
    c8.pc        = 0xFFE;
    c8.I         = 0xFFF;
    c8.sp        = C8_STACK_SIZE;
    c8.stack[15] = 0xFFE;
    c8.fonts[0]  = C8_SMALLFONT_FISH;
    c8.fonts[1]  = C8_BIGFONT_FISH;
    c8.mode      = C8_MODE_SCHIP;
    TEST_ASSERT_EQUAL_INT(0, c8_validate(&c8));
}

void test_c8_validate_WhereValuesAreOutOfBounds(void) {
    C8 valid = c8;

    c8.pc    = 0xFFF;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(&c8));

    c8   = valid;
    c8.I = C8_MEMSIZE;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(&c8));

    c8    = valid;
    c8.sp = C8_STACK_SIZE + 1;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(&c8));

    c8           = valid;
    c8.stack[15] = 0xFFF;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(&c8));

    c8          = valid;
    c8.fonts[0] = C8_SMALLFONT_FISH + 1;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(&c8));

    c8          = valid;
    c8.fonts[1] = C8_BIGFONT_FISH + 1;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(&c8));

    c8      = valid;
    c8.mode = C8_MODE_SCHIP + 1;
    TEST_ASSERT_EQUAL_INT(C8_INVALID_STATE_EXCEPTION, c8_validate(&c8));
}
