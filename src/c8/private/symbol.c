/**
 * @file c8/private/symbol.c
 * @note NOT EXPORTED
 *
 * Stuff for parsing symbols and instructions for encoding CHIP-8 "assembly".
 */

#include "symbol.h"

#include "../common.h"
#include "exception.h"
#include "util.h"

#include <stdlib.h>
#include <string.h>

/**
  * Reserved identifier strings. Has to match `Symbol`.
  */
const char* c8_identifierStrings[] = {
    "",     C8_S_DT, C8_S_ST, C8_S_I,  C8_S_IP, C8_S_K, C8_S_F,
    C8_S_B, C8_S_DB, C8_S_DW, C8_S_DS, C8_S_HF, C8_S_R, NULL,
};

/**
 * Instruction strings. Has to match `Instruction`.
 */
const char* c8_instructionStrings[] = {
    C8_S_CLS, C8_S_RET, C8_S_JP,  C8_S_CALL, C8_S_SE,   C8_S_SNE, C8_S_LD,   C8_S_ADD,   C8_S_OR,
    C8_S_AND, C8_S_SUB, C8_S_SHR, C8_S_SUBN, C8_S_SHL,  C8_S_RND, C8_S_DRW,  C8_S_SKP,   C8_S_SKNP,
    C8_S_XOR, C8_S_SCD, C8_S_SCR, C8_S_SCL,  C8_S_EXIT, C8_S_LOW, C8_S_HIGH, C8_S_JP_V0, NULL,
};

/**
 * All valid instruction formats
 */
C8_InstructionFormat c8_formats[] = {
    { C8_I_SCD, 0x00C0, 1, { C8_SYM_INT4 }, { 0x000F } },
    { C8_I_CLS, 0x00E0, 0, { C8_SYM_NULL }, { 0 } },
    { C8_I_RET, 0x00EE, 0, { C8_SYM_NULL }, { 0 } },
    { C8_I_SCR, 0x00FB, 0, { C8_SYM_NULL }, { 0 } },
    { C8_I_SCL, 0x00FC, 0, { C8_SYM_NULL }, { 0 } },
    { C8_I_EXIT, 0x00FD, 0, { C8_SYM_NULL }, { 0 } },
    { C8_I_LOW, 0x00FE, 0, { C8_SYM_NULL }, { 0 } },
    { C8_I_HIGH, 0x00FF, 0, { C8_SYM_NULL }, { 0 } },
    { C8_I_JP, 0x1000, 1, { C8_SYM_INT12 }, { 0x0FFF } },
    { C8_I_CALL, 0x2000, 1, { C8_SYM_INT12 }, { 0x0FFF } },
    { C8_I_SE, 0x3000, 2, { C8_SYM_V, C8_SYM_INT8 }, { 0x0F00, 0x00FF } },
    { C8_I_SNE, 0x4000, 2, { C8_SYM_V, C8_SYM_INT8 }, { 0x0F00, 0x00FF } },
    { C8_I_SE, 0x5000, 2, { C8_SYM_V, C8_SYM_V }, { 0x0F00, 0x00F0 } },
    { C8_I_LD, 0x6000, 2, { C8_SYM_V, C8_SYM_INT8 }, { 0x0F00, 0x00FF } },
    { C8_I_ADD, 0x7000, 2, { C8_SYM_V, C8_SYM_INT8 }, { 0x0F00, 0x00FF } },
    { C8_I_LD, 0x8000, 2, { C8_SYM_V, C8_SYM_V }, { 0x0F00, 0x00F0 } },
    { C8_I_OR, 0x8001, 2, { C8_SYM_V, C8_SYM_V }, { 0x0F00, 0x00F0 } },
    { C8_I_AND, 0x8002, 2, { C8_SYM_V, C8_SYM_V }, { 0x0F00, 0x00F0 } },
    { C8_I_XOR, 0x8003, 2, { C8_SYM_V, C8_SYM_V }, { 0x0F00, 0x00F0 } },
    { C8_I_ADD, 0x8004, 2, { C8_SYM_V, C8_SYM_V }, { 0x0F00, 0x00F0 } },
    { C8_I_SUB, 0x8005, 2, { C8_SYM_V, C8_SYM_V }, { 0x0F00, 0x00F0 } },
    { C8_I_SHR, 0x8006, 2, { C8_SYM_V, C8_SYM_V }, { 0x0F00, 0x00F0 } }, // For decoding
    { C8_I_SHR, 0x8006, 1, { C8_SYM_V }, { 0x0F00 } }, // For encoding
    { C8_I_SUBN, 0x8007, 2, { C8_SYM_V, C8_SYM_V }, { 0x0F00, 0x00F0 } },
    { C8_I_SHL, 0x800E, 2, { C8_SYM_V, C8_SYM_V }, { 0x0F00, 0x00F0 } }, // For decoding
    { C8_I_SHL, 0x800E, 1, { C8_SYM_V }, { 0x0F00 } }, // For encoding
    { C8_I_SNE, 0x9000, 2, { C8_SYM_V, C8_SYM_V }, { 0x0F00, 0x00F0 } },
    { C8_I_LD, 0xA000, 2, { C8_SYM_I, C8_SYM_INT12 }, { 0x0000, 0x0FFF } },
    { C8_I_JP_V0, 0xB000, 1, { C8_SYM_INT12 }, { 0x0FFF } }, // For decoding
    { C8_I_JP, 0xB000, 2, { C8_SYM_V, C8_SYM_INT12 }, { 0x0000, 0x0FFF } }, // For encoding
    { C8_I_RND, 0xC000, 2, { C8_SYM_V, C8_SYM_INT8 }, { 0x0F00, 0x00FF } },
    { C8_I_DRW, 0xD000, 3, { C8_SYM_V, C8_SYM_V, C8_SYM_INT4 }, { 0x0F00, 0x00F0, 0x000F } },
    { C8_I_SKP, 0xE09E, 1, { C8_SYM_V }, { 0x0F00 } },
    { C8_I_SKNP, 0xE0A1, 1, { C8_SYM_V }, { 0x0F00 } },
    { C8_I_LD, 0xF007, 2, { C8_SYM_V, C8_SYM_DT }, { 0x0F00, 0x0000 } },
    { C8_I_LD, 0xF00A, 2, { C8_SYM_V, C8_SYM_K }, { 0x0F00, 0x0000 } },
    { C8_I_LD, 0xF015, 2, { C8_SYM_DT, C8_SYM_V }, { 0x0000, 0x0F00 } },
    { C8_I_LD, 0xF018, 2, { C8_SYM_ST, C8_SYM_V }, { 0x0000, 0x0F00 } },
    { C8_I_ADD, 0xF01E, 2, { C8_SYM_I, C8_SYM_V }, { 0x0000, 0x0F00 } },
    { C8_I_LD, 0xF029, 2, { C8_SYM_F, C8_SYM_V }, { 0x0000, 0x0F00 } },
    { C8_I_LD, 0xF030, 2, { C8_SYM_HF, C8_SYM_V }, { 0x0000, 0x0F00 } },
    { C8_I_LD, 0xF033, 2, { C8_SYM_B, C8_SYM_V }, { 0x0000, 0x0F00 } },
    { C8_I_LD, 0xF055, 2, { C8_SYM_IP, C8_SYM_V }, { 0x0000, 0x0F00 } },
    { C8_I_LD, 0xF065, 2, { C8_SYM_V, C8_SYM_IP }, { 0x0F00, 0x0000 } },
    { C8_I_LD, 0xF075, 2, { C8_SYM_R, C8_SYM_V }, { 0x0000, 0x0F00 } },
    { C8_I_LD, 0xF085, 2, { C8_SYM_V, C8_SYM_R }, { 0x0F00, 0x0000 } },
    { C8_I_NULL, 0, 0, { C8_SYM_NULL }, { 0 } },
};

C8_STATIC int
add_label(C8_LabelList* labels, const char* s, int len, int ln, const C8_Source* source);
C8_STATIC int
get_instruction_args(C8_Instruction* ins, C8_SymbolList* symbols, int idx, const C8_Source* source);
C8_STATIC int parse_instruction(C8_Instruction*);
C8_STATIC int reallocate_labels(C8_LabelList* labels);
C8_STATIC int reallocate_symbols(C8_SymbolList* symbols);
C8_STATIC int validate_instruction(C8_Instruction*, const C8_Source*);

/**
 * @brief Build an instruction from symbols beginning at idx
 *
 * This function builds an instruction from a completely parsed set of symbols
 * (with labels expanded).
 *
 * @param ins instruction_t to store instruction contents
 * @param symbols symbol list
 * @param idx symbols index of start of instruction
 * @param source source code, for error messages
 * @return instruction bytecode
 */
int c8_build_instruction(C8_Instruction*  ins,
                         C8_SymbolList*   symbols,
                         int              idx,
                         const C8_Source* source) {
    ins->cmd    = (C8_InstructionIdentifier) symbols->s[idx].value;
    ins->line   = symbols->s[idx].ln;
    ins->pcount = 0;

    if (get_instruction_args(ins, symbols, idx + 1, source) != 0) {
        return C8_SYNTAX_ERROR_EXCEPTION;
    }

    if (validate_instruction(ins, source) != 0) {
        return C8_SYNTAX_ERROR_EXCEPTION;
    }
    return parse_instruction(ins);
}

/**
 * @brief Check if the given string is a comment
 *
 * @param s the string to check
 * @return 1 if true, 0 if false
 */
int c8_is_comment(const char* s) { return s[0] == ';'; }

/**
 * @brief Check if given string is a DB identifier
 *
 * @return 1 if true, 0 if false
 */
int c8_is_db(const char* s) { return !strcmp(s, C8_S_DB); }

/**
 * @brief Check if given string is a DS identifier
 *
 * @return 1 if true, 0 if false
 */
int c8_is_ds(const char* s) { return !strcmp(s, C8_S_DS); }

/**
 * @brief Check if given string is a DW identifier
 *
 * @return 1 if true, 0 if false
 */
int c8_is_dw(const char* s) { return !strcmp(s, C8_S_DW); }

/**
 * @brief Check if the given string is an instruction
 *
 * @param s the string to check
 * @return instruction enumerator if true, -1 if false
 */
int c8_is_instruction(const char* s) {
    for (int i = 0; c8_instructionStrings[i]; i++) {
        if (!strcmp(s, c8_instructionStrings[i])) {
            return i;
        }
    }

    return -1;
}

/**
 * @brief Check if the given string is a label definition
 *
 * @param s the string to check
 * @return 1 if true, 0 if false
 */
int c8_is_label_definition(const char* s) {
    int len = strlen(s);
    if (len < 2) {
        return 0;
    }

    return s[len - 1] == ':';
}

/**
 * @brief Check if given string is a label reference
 *
 * This function checks if the given string is a label reference by
 * comparing it against the label list.
 * It returns the index of the label in the label list
 * if it is found, or -1 if it is not.
 *
 * This function assumes that the label list has been populated
 * (e.g. `populate_labels()` has been called).
 *
 * @param s string to check
 * @param labels label list to check from
 * @return label index if true, -1 otherwise
 */
int c8_is_label(const char* s, const C8_LabelList* labels) {
    if (strlen(s) == 0) {
        return -1;
    }

    for (int i = 0; i < labels->len; i++) {
        if (!strcmp(s, labels->l[i].identifier)) {
            return i;
        }
    }

    return -1;
}

/**
 * @brief Check if the given string represents a V register
 *
 * This function checks if the given string starts with 'V' or 'v'
 * and is followed by exactly one valid hexadecimal digit (0-9, A-F, a-f).
 * It returns the register number if it is a valid V register,
 * or -1 if it is not.
 *
 * @param s string to check
 * @return V register number if true, -1 otherwise
 */
int c8_is_register(const char* s) {
    return ((*s == 'V' || *s == 'v') && strlen(s) == 2) ? c8_hex_to_int(s[1]) : -1;
}

/**
 * @brief Check if given string is a reserved identifier
 *
 * This function checks if the given string is one of the reserved identifiers
 * defined in `c8_identifierStrings`. It returns the index of the identifier
 * if it is found, or -1 if it is not.
 *
 * @param s string to check
 * @return type of identifier if true, -1 otherwise
 */
int c8_is_reserved_identifier(const char* s) {
    for (int i = 1; c8_identifierStrings[i]; i++) {
        if (!strcmp(s, c8_identifierStrings[i])) {
            return i;
        }
    }

    return -1;
}

/**
 * @brief Get the next symbol
 *
 * This function retrieves the next available symbol in the symbol list.
 * If the symbol list is empty, it initializes the first symbol.
 * If the symbol list is full, it reallocates the symbol list to accommodate
 * more symbols.
 *
 * If symbols is `NULL`, the symbol list is `NULL`, or the symbol list could not
 * be reallocated, it returns `NULL`.
 *
 * @param symbols symbol list to get next symbol from
 *
 * @return first empty symbol in symbol table
 */
C8_Symbol* c8_next_symbol(C8_SymbolList* symbols) {
    if (!symbols || !symbols->s) {
        return NULL;
    }
    if (symbols->len == 0) {
        symbols->len++;
        return &symbols->s[0];
    }

    if (symbols->len + 1 >= symbols->ceil && reallocate_symbols(symbols) < 0) {
        return NULL;
    }
    symbols->len++;

    return &symbols->s[symbols->len - 1];
}

/**
 * @brief Populate label list from lines
 *
 * This function scans through the lines of code and identifies label definitions.
 * It checks the start of each line for label definitions (words ending with a
 * colon) and adds them to the label list.
 *
 * This function assumes that comments have been removed from the lines.
 *
 * @param source source code to scan
 * @param labels label list to populate
 *
 * @return 1 if success, 0 or error code otherwise
 */
int c8_populate_labels(const C8_Source* source, C8_LabelList* labels) {
    for (int i = 0; i < source->lineCount; i++) {
        const char* s = source->lines[i] + strspn(source->lines[i], C8_WORD_DELIMITERS);
        int         len;

        while ((len = strcspn(s, C8_WORD_DELIMITERS)) > 1 && s[len - 1] == ':') {
            int result = add_label(labels, s, len - 1, i + 1, source);
            if (result < 0) {
                return result;
            }
            s += len;
            s += strspn(s, C8_WORD_DELIMITERS);
        }
    }

    return 1;
}

/**
 * @brief Get byte indexes of label definitions from completed symbol table
 *
 * This function resolves label definitions in the symbol list and populates
 * the label list with the byte index of each label definition. It iterates
 * through the symbols, keeping track of the current byte position in the
 * program. When it encounters a label definition, it records the current byte
 * position in the label list. It also increments the byte position based on
 * the type of symbol encountered (e.g., `SYM_DB` increments by 1,
 * `SYM_INSTRUCTION` and `SYM_DW` increment by 2).
 *
 * This function assumes that the symbol list has been populated and that
 * the symbols have been parsed correctly. It also assumes that the label list
 * has been initialized.
 *
 * This function will return 0 if all labels were resolved successfully, or
 * `C8_SYNTAX_ERROR_EXCEPTION` if there was a failure (e.g., if a label in the
 * label list has no definition in the symbol list).
 *
 * @param symbols list of symbols
 * @param labels list of labels
 *
 * @return 0 if success, C8_SYNTAX_ERROR_EXCEPTION if failure
 */
int c8_resolve_labels(C8_SymbolList* symbols, C8_LabelList* labels) {
    int byte     = C8_PROG_START;
    int labelIdx = 0;
    for (int i = 0; i < symbols->len; i++) {
        if (labelIdx == labels->len) {
            return 0; // All labels resolved successfully
        }

        switch (symbols->s[i].type) {
        case C8_SYM_LABEL_DEFINITION:
            labels->l[labelIdx++].byte = byte;
            break;
        case C8_SYM_DB:
            byte++;
            break;
        case C8_SYM_INSTRUCTION:
        case C8_SYM_DW:
            byte += 2;
        default:
            break;
        }
    }

    return labelIdx == labels->len ? 0 : C8_SYNTAX_ERROR_EXCEPTION;
}

/**
 * @brief Substitute label symbols with their corresponding int value
 *
 * This function replaces all symbols of type `C8_SYM_LABEL` in the symbol list
 * with their corresponding byte value from the label list. It checks if the
 * label exists and throws an `C8_INVALID_SYMBOL_EXCEPTION` if it does not.
 *
 * This function assumes that the label list has been populated and that their
 * byte values have been set correctly.
 *
 * @param symbols symbols to search
 * @param labels labels to search
 * @param source source code, for error messages
 * @return 0 on success, C8_SYNTAX_ERROR_EXCEPTION on failure
 */
int c8_substitute_labels(C8_SymbolList* symbols, C8_LabelList* labels, const C8_Source* source) {
    for (int i = 0; i < symbols->len; i++) {
        if (symbols->s[i].type == C8_SYM_LABEL) {
            if (symbols->s[i].value >= labels->len) {
                C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION,
                             "Label does not exist.\nLine %d: %s",
                             symbols->s[i].ln,
                             source->linesUnformatted[symbols->s[i].ln - 1]);
                return C8_SYNTAX_ERROR_EXCEPTION;
            }
            symbols->s[i].type  = C8_SYM_INT12;
            symbols->s[i].value = labels->l[symbols->s[i].value].byte;
        }
    }

    return 0;
}

/**
 * @brief Add a label to the label list
 *
 * The identifier is stored in upper case. It must be unique, and can not be the
 * name of an instruction, register, or reserved identifier.
 *
 * @param labels label list to add to
 * @param s start of the label's identifier
 * @param len length of the label's identifier
 * @param ln line number
 * @param source source code, for error messages
 *
 * @return 0 if success, exception code otherwise
 */
C8_STATIC int
add_label(C8_LabelList* labels, const char* s, int len, int ln, const C8_Source* source) {
    char identifier[C8_LABEL_IDENTIFIER_SIZE];

    if (len >= C8_LABEL_IDENTIFIER_SIZE) {
        C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION,
                     "Label is too long (maximum is %d characters).\nLine %d: %s",
                     C8_LABEL_IDENTIFIER_SIZE - 1,
                     ln,
                     source->linesUnformatted[ln - 1]);
        return C8_SYNTAX_ERROR_EXCEPTION;
    }

    memcpy(identifier, s, len);
    identifier[len] = '\0';
    c8_to_upper(identifier);

    if (c8_is_instruction(identifier) >= 0 || c8_is_register(identifier) >= 0
        || c8_is_reserved_identifier(identifier) >= 0) {
        C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION,
                     "Label name is reserved.\nLine %d: %s",
                     ln,
                     source->linesUnformatted[ln - 1]);
        return C8_SYNTAX_ERROR_EXCEPTION;
    }

    if (c8_is_label(identifier, labels) >= 0) {
        C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION,
                     "Duplicate label definition.\nLine %d: %s",
                     ln,
                     source->linesUnformatted[ln - 1]);
        return C8_SYNTAX_ERROR_EXCEPTION;
    }

    if (labels->len == labels->ceil) {
        int result = reallocate_labels(labels);
        if (result < 0) {
            return result;
        }
    }

    strcpy(labels->l[labels->len].identifier, identifier);
    labels->len++;
    return 0;
}

/**
 * @brief Get instruction arguments from symbols
 *
 * This function populates the instruction's parameters from the symbols
 * starting at the given index. It checks the type of each symbol and assigns
 * the value to the instruction's parameter array.
 *
 * If an integer argument is too large for the expected type, or there are more
 * arguments than any instruction has, it throws a `C8_SYNTAX_ERROR_EXCEPTION`.
 *
 * @param ins instruction to populate
 * @param symbols symbol list
 * @param idx index of first argument in symbols
 * @param source source code, for error messages
 *
 * @return 0 if success, exception code otherwise.
 */
C8_STATIC int get_instruction_args(C8_Instruction*  ins,
                                   C8_SymbolList*   symbols,
                                   int              idx,
                                   const C8_Source* source) {
    int j   = 0;
    int max = 0;
    for (int i = idx; i < symbols->len; i++) {
        switch (symbols->s[i].type) {
        case C8_SYM_V:
        case C8_SYM_INT12:
            max = 0xFFF;
            // fall through
        case C8_SYM_INT8:
            max = max == 0 ? 0xFF : max;
            // fall through
        case C8_SYM_INT4:
            max = max == 0 ? 0xF : max;
            if (symbols->s[i].value > max) {
                C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION,
                             "Line %d: Integer argument too big: %d",
                             symbols->s[i].ln,
                             symbols->s[i].value);
                return C8_SYNTAX_ERROR_EXCEPTION;
            }
            // fall through
        case C8_SYM_B:
        case C8_SYM_DT:
        case C8_SYM_F:
        case C8_SYM_I:
        case C8_SYM_IP:
        case C8_SYM_K:
        case C8_SYM_ST:
        case C8_SYM_HF:
        case C8_SYM_R:
            if (j == C8_MAX_PARAMS) {
                C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION,
                             "Too many arguments.\nLine %d: %s",
                             symbols->s[i].ln,
                             source->linesUnformatted[symbols->s[i].ln - 1]);
                return C8_SYNTAX_ERROR_EXCEPTION;
            }
            ins->p[j]     = symbols->s[i].value;
            ins->ptype[j] = symbols->s[i].type;
            ins->pcount++;
            break;
        default:
            i = symbols->len;
            break;
        }
        j++;
    }

    return 0;
}

/**
 * @brief Get bytecode value of instruction
 *
 * This function takes an instruction and returns its bytecode value.
 * It uses the instruction format to determine how to encode the parameters
 * and combines them with the base value of the instruction format.
 *
 * @param ins instruction to get bytecode of
 * @return bytecode of instruction ins
 */
C8_STATIC int parse_instruction(C8_Instruction* ins) {
    uint16_t result = ins->format->base;
    for (int j = 0; j < ins->pcount; j++) {
        if (ins->format->pmask[j]) {
            result |= ins->p[j] << c8_shift(ins->format->pmask[j]);
        }
    }

    // One-operand SHR and SHL shift Vx in place, so Vx is also Vy
    if (ins->pcount == 1 && (ins->cmd == C8_I_SHR || ins->cmd == C8_I_SHL)) {
        result |= ins->p[0] << 4;
    }
    return result;
}

/**
 * @brief Validate the given instruction against legal instruction formats
 *
 * If successful, `ins->format` will be populated with the matching format.
 * If the instruction is invalid, an `C8_INVALID_INSTRUCTION_EXCEPTION` will be
 * thrown.
 *
 * @param ins instruction to validate
 * @param source source code, for error messages
 *
 * @return 0 if success, non-zero if failure
 */
C8_STATIC int validate_instruction(C8_Instruction* ins, const C8_Source* source) {
    int match;
    for (int i = 0; c8_formats[i].cmd != C8_I_NULL; i++) {
        C8_InstructionFormat* f = &c8_formats[i];
        if (ins->pcount == f->pcount && ins->cmd == f->cmd) {
            match = 1;
            for (int j = 0; j < ins->pcount; j++) {
                switch (ins->ptype[j]) {
                case C8_SYM_INT:
                case C8_SYM_INT4:
                case C8_SYM_INT8:
                case C8_SYM_INT12:
                    if (f->ptype[j] == C8_SYM_INT12 && ins->p[j] < 0x1000) {
                        ins->ptype[j] = C8_SYM_INT12;
                    } else if (f->ptype[j] == C8_SYM_INT8 && ins->p[j] < 0x100) {
                        ins->ptype[j] = C8_SYM_INT8;
                    } else if (f->ptype[j] == C8_SYM_INT4 && ins->p[j] < 0x10) {
                        ins->ptype[j] = C8_SYM_INT4;
                    }
                default:
                    break;
                }

                if (ins->ptype[j] != f->ptype[j]) {
                    match = 0;
                    break;
                }

                // A register that is not part of the bytecode can only be V0
                if (f->ptype[j] == C8_SYM_V && !f->pmask[j] && ins->p[j] != 0) {
                    match = 0;
                    break;
                }
            }

            if (match) {
                ins->format = f;
                return 0;
            }
        }
    }

    C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION,
                 "Line %d: %s",
                 ins->line,
                 source->linesUnformatted[ins->line - 1]);
    return C8_SYNTAX_ERROR_EXCEPTION;
}

/**
 * @brief Expand label list
 *
 * This function expands the label list by allocating room for
 * `C8_LABEL_CEILING` more labels.
 *
 * @param labels label list
 *
 * @return 1 if success, exception code otherwise.
 */
C8_STATIC int reallocate_labels(C8_LabelList* labels) {
    int       newCeiling = labels->ceil + C8_LABEL_CEILING;
    C8_Label* newlabels  = (C8_Label*) realloc(labels->l, sizeof(C8_Label) * newCeiling);
    if (!newlabels) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION, "Failed to allocate memory for labels.");
        return C8_INVALID_STATE_EXCEPTION;
    }
    memset(newlabels + labels->ceil, 0, sizeof(C8_Label) * C8_LABEL_CEILING);
    labels->l    = newlabels;
    labels->ceil = newCeiling;

    return 1;
}

/**
 * @brief Expand symbol list
 *
 * This function expands the symbol list by allocating more memory for it.
 * It reallocates the symbol list to a block with room for `C8_SYMBOL_CEILING`
 * more symbols, which are set to zero. This is necessary when the symbol list is
 * full and more symbols need to be added.
 *
 * @param symbols symbol list
 *
 * @return 1 if success, exception code otherwise.
 */
C8_STATIC int reallocate_symbols(C8_SymbolList* symbols) {
    int        newCeiling = symbols->ceil + C8_SYMBOL_CEILING;
    C8_Symbol* newsym     = (C8_Symbol*) realloc(symbols->s, sizeof(C8_Symbol) * newCeiling);
    if (!newsym) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION, "Failed to allocate memory for symbols.");
        return C8_INVALID_STATE_EXCEPTION;
    }
    memset(newsym + symbols->ceil, 0, sizeof(C8_Symbol) * C8_SYMBOL_CEILING);
    symbols->s    = newsym;
    symbols->ceil = newCeiling;

    return 1;
}

/**
 * @brief Find the bits needed to shift to OR a parameter into an instruction
 *
 * This function finds the bits needed to shift to OR a parameter into an instruction.
 * It is used to determine the position of parameters in the instruction bytecode.
 *
 * This is a workaround for the fact that the instruction formats are not
 * defined in a way that allows for easy bit manipulation.
 *
 * @param fmt `C8_InstructionFormat` pformat to check
 *
 * @return number of bits to shift
 */
int c8_shift(uint16_t fmt) {
    C8_STATIC const int table[6][2] = {
        { 0xF000, 12 }, // a
        { 0x000F, 0 }, // b
        { 0x00FF, 0 }, // kk
        { 0x0FFF, 0 }, // nnn
        { 0x0F00, 8 }, // x
        { 0x00F0, 4 }, // y
    };

    for (int i = 0; i < 6; i++) {
        if (fmt == table[i][0]) {
            return table[i][1];
        }
    }
    return 0; // Unreachable for valid fmt values
}
