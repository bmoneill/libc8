/**
 * @file c8/encode.c
 *
 * Base assembler code
 */

#include "encode.h"

#include "common.h"
#include "private/exception.h"
#include "private/symbol.h"
#include "private/util.h"

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VERBOSE_PRINT(a, ...)                                                                      \
    if (a & C8_ARG_VERBOSE) {                                                                      \
        printf(__VA_ARGS__);                                                                       \
    }

C8_STATIC int  c8_initialize_labels(C8_LabelList*);
C8_STATIC int  c8_initialize_symbols(C8_SymbolList*);
C8_STATIC int  c8_line_count(const char*);
C8_STATIC int  c8_parse_line(char*, int, C8_SymbolList*, const C8_LabelList*);
C8_STATIC int  c8_parse_string(char*, int, C8_SymbolList*);
C8_STATIC int  c8_parse_word(char*, const char*, int, C8_Symbol*, const C8_LabelList*);
C8_STATIC void c8_print_bytecode(const uint8_t*, int);
C8_STATIC void c8_put16(uint8_t*, uint16_t, int);
C8_STATIC void c8_split_lines(char**, char*);
C8_STATIC int  c8_tokenize(char**, char*, const char*, int);
C8_STATIC int  c8_write(uint8_t*, size_t, C8_SymbolList*);

char**         c8_lines;
char**         c8_linesUnformatted;
int            c8_lineCount;

/**
 * @brief Parse the given string
 *
 * This is the main assembler function.
 *
 * This function generates bytecode from the given assembly code.
 *
 * @param s string containing assembly code
 * @param out pointer to write bytecode to
 * @param outSize size of out in bytes
 * @param args command line arguments
 *
 * @return length of resulting bytecode, or exception code if failure.
 */
int c8_encode(const char* s, uint8_t* out, size_t outSize, int args) {
#define C8_ENCODE_CLEANUP                                                                          \
    for (int i = 0; c8_linesUnformatted && i < c8_lineCount; i++) {                                \
        free(c8_linesUnformatted[i]);                                                              \
    }                                                                                              \
    free(scpy);                                                                                    \
    free(symbols.s);                                                                               \
    free(labels.l);                                                                                \
    free(c8_lines);                                                                                \
    free(c8_linesUnformatted);                                                                     \
    c8_lines             = NULL;                                                                   \
    c8_linesUnformatted  = NULL;                                                                   \
    c8_lineCount         = 0;

    char* scpy           = strdup(s);
    int   count          = 0;
    int   validLineCount = 0;
    c8_lineCount         = c8_line_count(s);
    C8_LabelList  labels;
    C8_SymbolList symbols;

    c8_initialize_labels(&labels);
    c8_initialize_symbols(&symbols);
    c8_lines            = (char**) calloc(c8_lineCount, sizeof(char*));
    c8_linesUnformatted = (char**) calloc(c8_lineCount, sizeof(char*));

    if (!scpy || !labels.l || !symbols.s || !c8_lines || !c8_linesUnformatted) {
        C8_EXCEPTION(C8_INVALID_STATE_EXCEPTION, "Failed to allocate memory for assembler.");
        C8_ENCODE_CLEANUP;
        return C8_INVALID_STATE_EXCEPTION;
    }

    VERBOSE_PRINT(args, "Getting tokens from input\n");
    c8_split_lines(c8_lines, scpy);

    /*Copy lines to c8_lines_unformatted */
    for (int i = 0; i < c8_lineCount; i++) {
        c8_linesUnformatted[i] = strdup(c8_lines[i]);
        c8_lines[i]            = c8_remove_comment(c8_lines[i]);
        c8_lines[i]            = c8_trim(c8_lines[i]);
        if (strlen(c8_lines[i]) > 0) {
            validLineCount++;
        }
    }

    if (validLineCount == 0) {
        C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION, "No valid tokens found in input.");
        C8_ENCODE_CLEANUP;
        return C8_SYNTAX_ERROR_EXCEPTION;
    }

    VERBOSE_PRINT(args, "Populating identifiers in label map\n");
    int result = c8_populate_labels(&labels);
    if (result < 0) {
        VERBOSE_PRINT(args, "Failed to populate labels\n");
        C8_ENCODE_CLEANUP;
        return result;
    }

    VERBOSE_PRINT(args, "Populating symbol list\n");
    for (int i = 0; i < c8_lineCount; i++) {
        result = c8_parse_line(c8_lines[i], i + 1, &symbols, &labels);
        if (result < 0) {
            VERBOSE_PRINT(args, "Failed to parse line %d\n", i + 1);
            C8_ENCODE_CLEANUP;
            return result;
        }
    }

    VERBOSE_PRINT(args, "Resolving label addresses\n");
    if ((result = c8_resolve_labels(&symbols, &labels)) != 0) {
        VERBOSE_PRINT(args, "Failed to resolve labels\n");
        C8_ENCODE_CLEANUP;
        return result;
    }

    VERBOSE_PRINT(args, "Substituting label addresses in symbol table\n");
    result = c8_substitute_labels(&symbols, &labels);
    if (result != 0) {
        VERBOSE_PRINT(args, "Failed to substitute labels\n");
        C8_ENCODE_CLEANUP;
        return result;
    }

    VERBOSE_PRINT(args, "Writing output\n");
    count = c8_write(out, outSize, &symbols);
    if (args & C8_ARG_VERBOSE) {
        c8_print_bytecode(out, count);
    }

    C8_ENCODE_CLEANUP;
    return count;
}

/**
 * @brief Remove comment from string if exists
 *
 * A comment starts at the first ';' that is not inside of a double-quoted
 * string. Whitespace before the comment is also removed.
 *
 * @param s string to remove comment from
 * @return string without comment
 */
char* c8_remove_comment(char* s) {
    int inString = 0;

    for (size_t i = 0; s[i] != '\0'; i++) {
        if (s[i] == '"') {
            inString = !inString;
        } else if (s[i] == ';' && !inString) {
            while (i > 0 && isspace((unsigned char) s[i - 1])) {
                i--;
            }
            s[i] = '\0';
            break;
        }
    }

    return s;
}

/**
 * @brief Initialize label list
 *
 * @param labels label list to initialize
 *
 * @return 0
 */
C8_STATIC int c8_initialize_labels(C8_LabelList* labels) {
    labels->l    = (C8_Label*) calloc(C8_LABEL_CEILING, sizeof(C8_Label));
    labels->len  = 0;
    labels->ceil = C8_LABEL_CEILING;
    return 0;
}

/**
 * @brief Initialize symbol list
 *
 * @param symbols symbol list to initialize
 *
 * @return 0
 */
C8_STATIC int c8_initialize_symbols(C8_SymbolList* symbols) {
    symbols->s    = (C8_Symbol*) calloc(C8_SYMBOL_CEILING, sizeof(C8_Symbol));
    symbols->len  = 0;
    symbols->ceil = C8_SYMBOL_CEILING;
    return 0;
}

/**
 * @brief Get line count of s
 *
 * @param s string to count lines from
 *
 * @return line count
 */
C8_STATIC int c8_line_count(const char* s) {
    int ln = 1;
    while (*s) {
        if (*s == '\n') {
            ln++;
        }
        s++;
    }
    return ln;
}

/**
 * @brief Generate symbols for the given line
 *
 * A line may start with label definitions, which may be followed by
 * instructions and data.
 *
 * @param s line string
 * @param ln line number
 * @param symbols symbol list
 * @param labels label list
 *
 * @return 0 if success, exception code otherwise
 */
C8_STATIC int c8_parse_line(char* s, int ln, C8_SymbolList* symbols, const C8_LabelList* labels) {
    s = c8_remove_comment(s);
    s = c8_trim(s);
    if (strlen(s) == 0) {
        // empty line
        return 0;
    }

    char* words[C8_ENCODE_MAX_WORDS + 1];
    int   hasInstruction = 0;

    // Strings have to be separated from the line before it is tokenized
    char* string = strchr(s, '"');
    if (string) {
        *string++ = '\0';
    }

    int wc = c8_tokenize(words, s, C8_WORD_DELIMITERS, C8_ENCODE_MAX_WORDS + 1);
    if (wc > C8_ENCODE_MAX_WORDS) {
        C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION,
                     "Line %d: Too many words (maximum is %d)",
                     ln,
                     C8_ENCODE_MAX_WORDS);
        return C8_SYNTAX_ERROR_EXCEPTION;
    }

    for (int i = 0; i < wc; i++) {
        c8_to_upper(words[i]);

        // Special case for strings
        if (string && i == wc - 1 && c8_is_ds(words[i])) {
            return c8_parse_string(string, ln, symbols);
        }

        C8_Symbol* sym = c8_next_symbol(symbols);
        if (!sym) {
            return C8_INVALID_STATE_EXCEPTION;
        }

        int ret = c8_parse_word(words[i], i + 1 < wc ? words[i + 1] : NULL, ln, sym, labels);
        if (ret < 0) {
            return ret;
        }

        switch (sym->type) {
        case C8_SYM_INSTRUCTION:
        case C8_SYM_DB:
        case C8_SYM_DW:
            hasInstruction = 1;
            break;
        default:
            // Labels have to be defined first, operands have to follow an instruction
            if ((sym->type == C8_SYM_LABEL_DEFINITION) == hasInstruction) {
                C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION,
                             "Line %d: Unexpected symbol '%s'",
                             ln,
                             words[i]);
                return C8_SYNTAX_ERROR_EXCEPTION;
            }
            break;
        }

        if (ret > 0 && i + 2 < wc) {
            // There are more values, so replace the parsed one with another .DB or .DW
            words[i + 1] = words[i];
        } else {
            i += ret;
        }
    }

    if (string) {
        C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION, "Line %d: Unexpected string", ln);
        return C8_SYNTAX_ERROR_EXCEPTION;
    }

    return 0;
}

/**
 * @brief Generate symbols for the given string
 *
 * @param s string contents, starting after the opening quote
 * @param ln line number
 * @param symbols symbol list
 *
 * @return 0 if success, exception code otherwise
 */
C8_STATIC int c8_parse_string(char* s, int ln, C8_SymbolList* symbols) {
    char* end = strchr(s, '"');
    if (!end) {
        C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION, "Line %d: Unterminated string", ln);
        return C8_SYNTAX_ERROR_EXCEPTION;
    }

    *end = '\0';
    if (strlen(c8_trim(end + 1)) > 0) {
        C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION,
                     "Line %d: Unexpected characters after string: %s",
                     ln,
                     c8_trim(end + 1));
        return C8_SYNTAX_ERROR_EXCEPTION;
    }

    for (; *s; s++) {
        C8_Symbol* sym = c8_next_symbol(symbols);
        if (!sym) {
            return C8_INVALID_STATE_EXCEPTION;
        }
        sym->type  = C8_SYM_DB;
        sym->value = (uint8_t) *s;
        sym->ln    = ln;
    }

    return 0;
}

/**
 * @brief Generate symbol for the given word
 *
 * Labels take precedence over integers, so `XA` is a reference to the label `XA`
 * if it is defined, and the integer 10 otherwise.
 *
 * @param s word string
 * @param next next word string
 * @param ln line number
 * @param sym symbol to populate
 * @param labels label list
 *
 * @return number of words to skip, or exception code if failure
 */
C8_STATIC int
c8_parse_word(char* s, const char* next, int ln, C8_Symbol* sym, const C8_LabelList* labels) {
    int value;
    sym->ln = ln;
    s       = c8_trim(s);
    c8_to_upper(s);

    if (c8_is_label_definition(s) == 1) {
        s[strlen(s) - 1] = '\0';
        sym->type        = C8_SYM_LABEL_DEFINITION;
        if ((value = c8_is_label(s, labels)) >= 0) {
            sym->value = value;
        }
        return 0;
    } else if ((value = c8_is_instruction(s)) >= 0) {
        sym->type  = C8_SYM_INSTRUCTION;
        sym->value = value;
        return 0;
    } else if (c8_is_db(s) || c8_is_dw(s)) {
        int max = c8_is_db(s) ? UINT8_MAX : UINT16_MAX;
        value   = next ? c8_parse_int(next) : -1;
        if (value < 0 || value > max) {
            C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION,
                         "Line %d: %s value %s: '%s'",
                         ln,
                         s,
                         value < 0 ? "missing or invalid" : "too big",
                         next ? next : "");
            return C8_SYNTAX_ERROR_EXCEPTION;
        }
        sym->type  = c8_is_db(s) ? C8_SYM_DB : C8_SYM_DW;
        sym->value = value;
        return 1;
    } else if (c8_is_ds(s)) {
        C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION, "Line %d: %s requires a quoted string", ln, s);
        return C8_SYNTAX_ERROR_EXCEPTION;
    } else if ((value = c8_is_register(s)) >= 0) {
        sym->type  = C8_SYM_V;
        sym->value = value;
        return 0;
    } else if ((value = c8_is_reserved_identifier(s)) >= 0) {
        sym->type = (C8_SymbolIdentifier) value;
        return 0;
    } else if ((value = c8_is_label(s, labels)) >= 0) {
        sym->type  = C8_SYM_LABEL;
        sym->value = value;
        return 0;
    } else if ((value = c8_parse_int(s)) > -1) {
        if (value < 0x10) {
            sym->type = C8_SYM_INT4;
        } else if (value < 0x100) {
            sym->type = C8_SYM_INT8;
        } else if (value < 0x1000) {
            sym->type = C8_SYM_INT12;
        } else {
            C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION, "Line %d: Integer too big: %s", ln, s);
            return C8_SYNTAX_ERROR_EXCEPTION;
        }
        sym->value = value;
        return 0;
    }

    C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION, "Line %d: Invalid symbol '%s'", ln, s);
    return C8_SYNTAX_ERROR_EXCEPTION;
}

/**
 * @brief Print bytecode in hexadecimal
 *
 * @param bytecode bytecode to print
 * @param len length of bytecode
 */
C8_STATIC void c8_print_bytecode(const uint8_t* bytecode, int len) {
    for (int i = 0; i < len; i++) {
        printf("%02X%c", bytecode[i], i % 16 == 15 || i == len - 1 ? '\n' : ' ');
    }
}

/**
 * @brief Write 16 bit int to f
 *
 * @param output where to write
 * @param n index to write to
 */
C8_STATIC void c8_put16(uint8_t* output, uint16_t n, int idx) {
    output[idx]     = (n >> 8) & 0xFF;
    output[idx + 1] = n & 0xFF;
}

/**
 * @brief Split string into lines
 *
 * Blank lines are kept, so the line at index `i` is line number `i + 1`.
 *
 * @param lines line array, has to fit `c8_line_count(s)` lines
 * @param s string to split
 */
C8_STATIC void c8_split_lines(char** lines, char* s) {
    int i      = 0;
    lines[i++] = s;
    while ((s = strchr(s, '\n'))) {
        *s++       = '\0';
        lines[i++] = s;
    }
}

/**
 * @brief split string into token array separated by delimeter
 *
 * @param tok token array
 * @param s string to tokenize
 * @param delim delimeter to separate tokens
 * @param maxTokens maximum number of tokens
 *
 * @return number of tokens
 */
C8_STATIC int c8_tokenize(char** tok, char* s, const char* delim, int maxTokens) {
    int   tokenCount = 0;
    char* token      = strtok(s, delim);
    while (token && tokenCount < maxTokens) {
        tok[tokenCount++] = token;
        token             = strtok(NULL, delim);
    }

    return tokenCount;
}

/**
 * @brief Convert symbols to bytes and write to output
 *
 * @param output output array
 * @param size size of output array
 * @param symbols symbol list
 *
 * @return length of bytecode, or exception code if failure
 */
C8_STATIC int c8_write(uint8_t* output, size_t size, C8_SymbolList* symbols) {
    int            ret;
    C8_Instruction ins;
    int            byte = 0;
    int            max  = C8_MEMSIZE - C8_PROG_START;

    if (size < (size_t) max) {
        max = size;
    }

    for (int i = 0; i < symbols->len; i++) {
        int len = 0;
        switch (symbols->s[i].type) {
        case C8_SYM_INSTRUCTION:
        case C8_SYM_DW:
            len = 2;
            break;
        case C8_SYM_DB:
            len = 1;
            break;
        default:
            break;
        }

        if (byte + len > max) {
            C8_EXCEPTION(C8_SYNTAX_ERROR_EXCEPTION, "Program too large.");
            return C8_SYNTAX_ERROR_EXCEPTION;
        }

        switch (symbols->s[i].type) {
        case C8_SYM_INSTRUCTION:
            ret = c8_build_instruction(&ins, symbols, i);

            if (ret < 0) {
                return ret;
            }
            c8_put16(output, ret, byte);
            i += ins.pcount;
            break;
        case C8_SYM_DB:
            output[byte] = symbols->s[i].value;
            break;
        case C8_SYM_DW:
            c8_put16(output, symbols->s[i].value, byte);
            break;
        default:
            break;
        }
        byte += len;
    }

    return byte;
}
