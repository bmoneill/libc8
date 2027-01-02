#include "unity.h"

#include "c8/common.h"
#include "c8/private/exception.h"
#include "c8/private/symbol.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_LINE_COUNT 10
#define MAX_LINE_LEN   50

C8_Instruction ins;
C8_SymbolList  symbols;
C8_LabelList   labels;
C8_Source      source;
const char*    empty = "\0";
int            fc    = 0;
char*          line0;

void           setUp(void) {
    symbols.s    = calloc(C8_SYMBOL_CEILING, sizeof(C8_Symbol));
    symbols.ceil = C8_SYMBOL_CEILING;
    labels.l     = calloc(C8_LABEL_CEILING, sizeof(C8_Label));
    labels.ceil  = C8_LABEL_CEILING;

    for (fc = 0; c8_formats[fc].cmd != C8_I_NULL; fc++)
        ;

    source.lines = malloc(MAX_LINE_COUNT * sizeof(char*));
    line0        = malloc(MAX_LINE_LEN * MAX_LINE_COUNT);
    for (int i = 0; i < MAX_LINE_COUNT; i++) {
        source.lines[i] = line0 + (i * MAX_LINE_LEN);
    }

    source.linesUnformatted = malloc(MAX_LINE_COUNT * sizeof(char*));
    for (int i = 0; i < MAX_LINE_COUNT; i++) {
        source.linesUnformatted[i] = line0 + (i * MAX_LINE_LEN);
    }

    source.lineCount = 0;

    memset(&ins, 0, sizeof(C8_Instruction));
    memset(line0, 0, MAX_LINE_LEN * MAX_LINE_COUNT);

    memset(labels.l, 0, C8_LABEL_CEILING * sizeof(C8_Label));
    labels.len  = 0;
    labels.ceil = C8_LABEL_CEILING;

    memset(symbols.s, 0, C8_SYMBOL_CEILING * sizeof(C8_Symbol));
    symbols.len  = 0;
    symbols.ceil = C8_SYMBOL_CEILING;
}

void tearDown(void) {
    free(symbols.s);
    free(labels.l);
    free(line0);
    free(source.lines);
    free(source.linesUnformatted);
}

void test_c8_is_comment_WhereCommentIsAtEndOfString(void) {
    const char* s = "Hello ; This is a comment";
    TEST_ASSERT_EQUAL_INT(0, c8_is_comment(s));
}

void test_c8_is_comment_WhereCommentIsEntireString(void) {
    const char* s = "; This is a comment";
    TEST_ASSERT_EQUAL_INT(1, c8_is_comment(s));
}

void test_c8_is_comment_WhereStringIsEmpty(void) { TEST_ASSERT_EQUAL_INT(0, c8_is_comment(empty)); }

void test_c8_is_comment_WhereNoCommentIsInString(void) {
    const char* s = "This is not a comment";
    TEST_ASSERT_EQUAL_INT(0, c8_is_comment(s));
}

void test_c8_is_db_WhereStringIsDB(void) { TEST_ASSERT_EQUAL_INT(1, c8_is_db(C8_S_DB)); }

void test_c8_is_db_WhereStringIsNotDB(void) { TEST_ASSERT_EQUAL_INT(0, c8_is_db(C8_S_DW)); }

void test_c8_is_db_WhereStringContainsDB(void) {
    const char* s = "Foo .DB";
    TEST_ASSERT_EQUAL_INT(0, c8_is_db(s));
}

void test_c8_is_db_WithTrailingChars(void) {
    const char* s = ".DB foo";
    TEST_ASSERT_EQUAL_INT(0, c8_is_db(s));
}

void test_c8_is_db_WhereStringIsEmpty(void) { TEST_ASSERT_EQUAL_INT(0, c8_is_db(empty)); }

void test_c8_is_dw_WhereStringIsDW(void) { TEST_ASSERT_EQUAL_INT(1, c8_is_dw(C8_S_DW)); }

void test_c8_is_dw_WhereStringIsNotDW(void) { TEST_ASSERT_EQUAL_INT(0, c8_is_dw(C8_S_DB)); }

void test_c8_is_dw_WhereStringContainsDW(void) {
    const char* s = "Foo .DW";
    TEST_ASSERT_EQUAL_INT(0, c8_is_dw(s));
}

void test_c8_is_dw_WithTrailingChars(void) {
    const char* s = ".DW foo";
    TEST_ASSERT_EQUAL_INT(0, c8_is_dw(s));
}

void test_c8_is_dw_WhereStringIsEmpty(void) { TEST_ASSERT_EQUAL_INT(0, c8_is_dw(empty)); }

void test_c8_is_instruction_WhereStringIsInstruction(void) {
    int ic = 0;
    for (ic = 0; c8_instructionStrings[ic] != NULL; ic++)
        ;

    int  i = rand() % ic;

    char s[16];
    strcpy(s, c8_instructionStrings[i]);

    TEST_ASSERT_EQUAL_INT(i, c8_is_instruction(s));
}

void test_c8_is_instruction_WhereStringIsNotInstruction(void) {
    const char* s = "Not an instruction";

    TEST_ASSERT_EQUAL_INT(-1, c8_is_instruction(s));
}

void test_c8_is_instruction_WhereStringIsEmpty(void) {
    TEST_ASSERT_EQUAL_INT(-1, c8_is_instruction(empty));
}

void test_c8_is_label_definition_WhereStringIsLabelDefinition(void) {
    const char* s = "L:";

    TEST_ASSERT_EQUAL_INT(1, c8_is_label_definition(s));
}

void test_c8_is_label_definition_WhereStringIsNotLabelDefinition(void) {
    const char* s = "L";

    TEST_ASSERT_EQUAL_INT(0, c8_is_label_definition(s));
}

void test_c8_is_label_definition_WhereStringIsEmpty(void) {
    TEST_ASSERT_EQUAL_INT(0, c8_is_label_definition(empty));
}

void test_c8_is_label_WhereStringIsLabel(void) {
    const char* s    = "L";

    labels.len       = 3;
    labels.l[0].byte = rand();
    strcpy(labels.l[0].identifier, "LABEL");
    labels.l[1].byte = rand();
    strcpy(labels.l[1].identifier, "ANOTHERLABEL");
    labels.l[2].byte = rand();
    strcpy(labels.l[2].identifier, "L");

    TEST_ASSERT_EQUAL_INT(2, c8_is_label(s, &labels));
}

void test_c8_is_label_WhereStringIsNotLabel(void) {
    const char* s    = "L";

    labels.len       = 3;
    labels.l[0].byte = rand();
    strcpy(labels.l[0].identifier, "LABEL");
    labels.l[1].byte = rand();
    strcpy(labels.l[1].identifier, "ANOTHERLABEL");
    labels.l[2].byte = rand();
    strcpy(labels.l[2].identifier, "L");

    TEST_ASSERT_EQUAL_INT(-1, c8_is_label("LABEL3", &labels));
}

void test_c8_is_label_WhereStringIsEmpty(void) {
    TEST_ASSERT_EQUAL_INT(-1, c8_is_label(empty, &labels));
}

void test_c8_is_register_WhereStringIsRegister_WhereRegisterIsUppercase(void) {
    const char* s = "V1";
    TEST_ASSERT_EQUAL_INT(1, c8_is_register(s));
}

void test_c8_is_register_WhereStringIsRegister_RegisterIsLowercase(void) {
    const char* s = "vf";
    TEST_ASSERT_EQUAL_INT(0xF, c8_is_register(s));
}

void test_c8_is_register_WhereStringIsNotRegister(void) {
    const char* s = "x4";
    TEST_ASSERT_EQUAL_INT(-1, c8_is_register(s));
}

void test_c8_is_register_WhereStringOnlyStartsWithRegister(void) {
    TEST_ASSERT_EQUAL_INT(-1, c8_is_register("V"));
    TEST_ASSERT_EQUAL_INT(-1, c8_is_register("V10"));
    TEST_ASSERT_EQUAL_INT(-1, c8_is_register("VZ"));
    TEST_ASSERT_EQUAL_INT(-1, c8_is_register("VEL"));
}

void test_c8_is_register_WhereStringIsEmpty(void) {
    TEST_ASSERT_EQUAL_INT(-1, c8_is_register(empty));
}

void test_c8_is_reserved_identifier_WhereStringIsReservedIdentifier(void) {
    int ic = 0;
    for (ic = 0; c8_identifierStrings[ic] != NULL; ic++)
        ;

    int  ident = rand() % ic;

    char s[16];
    strcpy(s, c8_identifierStrings[ident]);

    TEST_ASSERT_EQUAL_INT(ident, c8_is_reserved_identifier(s));
}

void test_c8_is_reserved_identifier_WhereStringIsNotReservedIdentifier(void) {
    const char* s = "Not reserved";

    TEST_ASSERT_EQUAL_INT(-1, c8_is_reserved_identifier(s));
}

void test_c8_is_reserved_identifier_WhereStringIsEmpty(void) {
    TEST_ASSERT_EQUAL_INT(-1, c8_is_reserved_identifier(empty));
}

void test_c8_next_symbol_WhereSymbolListIsEmpty(void) {
    memset(symbols.s, 0, C8_SYMBOL_CEILING);
    symbols.len  = 0;
    symbols.ceil = C8_SYMBOL_CEILING;

    TEST_ASSERT_EQUAL_PTR(&symbols.s[0], c8_next_symbol(&symbols));
}

void test_c8_next_symbol_WhereSymbolListIsNotEmptyOrFull(void) {
    memset(symbols.s, 0, C8_SYMBOL_CEILING);

    symbols.len       = 2;
    symbols.ceil      = C8_SYMBOL_CEILING;
    symbols.s[0].type = C8_SYM_INSTRUCTION;
    symbols.s[1].type = C8_SYM_IP;

    TEST_ASSERT_EQUAL_PTR(&symbols.s[2], c8_next_symbol(&symbols));
}

void test_c8_next_symbol_WhereSymbolListIsFull(void) {
    memset(symbols.s, C8_SYM_INSTRUCTION, C8_SYMBOL_CEILING);

    symbols.len       = C8_SYMBOL_CEILING;
    symbols.ceil      = C8_SYMBOL_CEILING;

    C8_Symbol* symbol = c8_next_symbol(&symbols);

    TEST_ASSERT_EQUAL_INT(C8_SYMBOL_CEILING + 1, symbols.len);
    TEST_ASSERT_EQUAL_INT(C8_SYMBOL_CEILING * 2, symbols.ceil);
    TEST_ASSERT_EQUAL_PTR(&symbols.s[C8_SYMBOL_CEILING], symbol);
    for (int i = C8_SYMBOL_CEILING; i < symbols.ceil; i++) {
        TEST_ASSERT_EQUAL_INT(C8_SYM_NULL, symbols.s[i].type);
    }
}

void test_c8_build_instruction_WhereInstructionIsValid(void) {
    c8_next_symbol(&symbols)->type = C8_SYM_INSTRUCTION;
    symbols.s[0].value             = C8_I_DRW;
    for (int i = 1; i <= 3; i++) {
        C8_Symbol* sym = c8_next_symbol(&symbols);
        sym->type      = i == 3 ? C8_SYM_INT4 : C8_SYM_V;
        sym->value     = i;
    }

    TEST_ASSERT_EQUAL_INT(0xD123, c8_build_instruction(&ins, &symbols, 0, &source));
    TEST_ASSERT_EQUAL_INT(3, ins.pcount);
}

void test_c8_build_instruction_WhereInstructionHasTooManyArguments(void) {
    c8_next_symbol(&symbols)->type = C8_SYM_INSTRUCTION;
    symbols.s[0].value             = C8_I_DRW;
    symbols.s[0].ln                = 1;
    for (int i = 0; i < 5; i++) {
        C8_Symbol* sym = c8_next_symbol(&symbols);
        sym->type      = i < 2 ? C8_SYM_V : C8_SYM_INT4;
        sym->ln        = 1;
    }

    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION,
                          c8_build_instruction(&ins, &symbols, 0, &source));
}

static int build_shift(C8_InstructionIdentifier cmd, int x) {
    c8_next_symbol(&symbols)->type = C8_SYM_INSTRUCTION;
    symbols.s[0].value             = cmd;
    C8_Symbol* sym                 = c8_next_symbol(&symbols);
    sym->type                      = C8_SYM_V;
    sym->value                     = x;
    return c8_build_instruction(&ins, &symbols, 0, &source);
}

void test_c8_build_instruction_WhereSHRHasOneOperand(void) {
    TEST_ASSERT_EQUAL_INT(0x8556, build_shift(C8_I_SHR, 5));
}

void test_c8_build_instruction_WhereSHLHasOneOperand(void) {
    TEST_ASSERT_EQUAL_INT(0x8AAE, build_shift(C8_I_SHL, 0xA));
}

void test_c8_populate_labels_WhereLinesIsEmpty(void) {
    int r = c8_populate_labels(&source, &labels);

    TEST_ASSERT_EQUAL_INT(1, r);
    TEST_ASSERT_EQUAL_INT(0, labels.len);
    TEST_ASSERT_EQUAL_STRING("\0", labels.l[0].identifier);
}

void test_c8_populate_labels_WhereLabelListIsEmpty(void) {
    sprintf(source.lines[0], "%s", "ADD V4, V5");
    sprintf(source.lines[1], "%s", "\0");
    sprintf(source.lines[2], "%s", "CLS");
    sprintf(source.lines[3], "%s", "RET");
    sprintf(source.lines[4], "%s", "SE V1, $55");
    source.lineCount = 5;

    int r            = c8_populate_labels(&source, &labels);
    TEST_ASSERT_EQUAL_INT(1, r);
    TEST_ASSERT_EQUAL_INT(0, labels.len);
    TEST_ASSERT_EQUAL_STRING("\0", labels.l[0].identifier);
}

void test_c8_populate_labels_WhereLinesHasMultipleLabelDefinitions(void) {
    sprintf(source.lines[0], "%s", "ADD V4, V5");
    sprintf(source.lines[1], "%s", "label:");
    sprintf(source.lines[2], "%s", "RET");
    sprintf(source.lines[3], "%s", "otherlabel:");
    sprintf(source.lines[4], "%s", "SE V1, $55");
    source.lineCount = 5;

    int r            = c8_populate_labels(&source, &labels);

    TEST_ASSERT_EQUAL_INT(1, r);
    TEST_ASSERT_EQUAL_INT(2, labels.len);
    TEST_ASSERT_EQUAL_STRING("LABEL", labels.l[0].identifier);
    TEST_ASSERT_EQUAL_STRING("OTHERLABEL", labels.l[1].identifier);
}

void test_c8_populate_labels_WhereLabelIsFollowedByInstruction(void) {
    sprintf(source.lines[0], "%s", "  first: second:\tCLS");
    sprintf(source.lines[1], "%s", "JP third:");
    source.lineCount = 2;

    int r            = c8_populate_labels(&source, &labels);

    TEST_ASSERT_EQUAL_INT(1, r);
    TEST_ASSERT_EQUAL_INT(2, labels.len);
    TEST_ASSERT_EQUAL_STRING("FIRST", labels.l[0].identifier);
    TEST_ASSERT_EQUAL_STRING("SECOND", labels.l[1].identifier);
}

void test_c8_populate_labels_WhereLabelIsDuplicate(void) {
    sprintf(source.lines[0], "%s", "loop:");
    sprintf(source.lines[1], "%s", "LOOP:");
    source.lineCount = 2;

    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, c8_populate_labels(&source, &labels));
}

void test_c8_populate_labels_WhereLabelIsReserved(void) {
    const char* reserved[] = { "add:", "v1:", "VF:", "dt:", ".DB:" };
    source.lineCount       = 1;

    for (size_t i = 0; i < sizeof(reserved) / sizeof(reserved[0]); i++) {
        sprintf(source.lines[0], "%s", reserved[i]);
        TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, c8_populate_labels(&source, &labels));
    }
}

void test_c8_populate_labels_WhereLabelIsLong(void) {
    char  line[C8_LABEL_IDENTIFIER_SIZE + 2];
    char* oldLine    = source.lines[0];
    source.lineCount = 1;
    source.lines[0]  = line;

    // Longest allowed label
    memset(line, 'A', sizeof(line));
    strcpy(line + C8_LABEL_IDENTIFIER_SIZE - 1, ":");
    TEST_ASSERT_EQUAL_INT(1, c8_populate_labels(&source, &labels));
    TEST_ASSERT_EQUAL_INT(1, labels.len);
    TEST_ASSERT_EQUAL_INT(C8_LABEL_IDENTIFIER_SIZE - 1, strlen(labels.l[0].identifier));

    // One character too long
    memset(line, 'B', sizeof(line));
    strcpy(line + C8_LABEL_IDENTIFIER_SIZE, ":");
    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, c8_populate_labels(&source, &labels));

    source.lines[0] = oldLine;
}

void test_c8_resolve_labels_WhereLabelListHasOneLabel_WhereSymbolListHasLabelDefinition(void) {

    symbols.len        = 3;
    symbols.s[0].type  = C8_SYM_INSTRUCTION;
    symbols.s[1].type  = C8_SYM_LABEL;
    symbols.s[1].value = 0;
    symbols.s[2].type  = C8_SYM_LABEL_DEFINITION;
    symbols.s[2].value = 0;
    symbols.s[3].type  = C8_SYM_INSTRUCTION;

    labels.len         = 1;
    sprintf(labels.l[0].identifier, "%s", "LABEL");

    int r = c8_resolve_labels(&symbols, &labels);
    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(0x202, labels.l[0].byte);
}

void test_c8_resolve_labels_WhereLabelListHasOneLabel_WhereSymbolListDoesNotHaveLabelDefinition(
    void) {

    symbols.len        = 2;
    symbols.s[0].type  = C8_SYM_INSTRUCTION;
    symbols.s[1].type  = C8_SYM_LABEL;
    symbols.s[1].value = 0;

    labels.len         = 1;
    sprintf(labels.l[0].identifier, "%s", "LABEL");

    int r = c8_resolve_labels(&symbols, &labels);
    TEST_ASSERT_NOT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(0, labels.l[0].byte);
}

void test_c8_resolve_labels_WhereLabelListHasMultipleLabels_WhereSymbolListHasLabelDefinitions(
    void) {

    symbols.len        = 5;
    symbols.s[0].type  = C8_SYM_INSTRUCTION;
    symbols.s[1].type  = C8_SYM_LABEL_DEFINITION;
    symbols.s[1].value = 0;
    symbols.s[2].type  = C8_SYM_INSTRUCTION;
    symbols.s[3].type  = C8_SYM_LABEL_DEFINITION;
    symbols.s[3].value = 1;
    symbols.s[4].type  = C8_SYM_INSTRUCTION;

    labels.len         = 2;
    sprintf(labels.l[0].identifier, "%s", "LABEL");
    sprintf(labels.l[1].identifier, "%s", "OTHERLABEL");

    int r = c8_resolve_labels(&symbols, &labels);
    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(0x202, labels.l[0].byte);
    TEST_ASSERT_EQUAL_INT(0x204, labels.l[1].byte);
}

void test_c8_resolve_labels_WhereSymbolListIsEmpty(void) {
    labels.len = 1;
    sprintf(labels.l[0].identifier, "%s", "LABEL");

    TEST_ASSERT_NOT_EQUAL_INT(0, c8_resolve_labels(&symbols, &labels));
}

void test_c8_resolve_labels_WhereLabelListIsEmpty(void) {

    symbols.len       = 1;
    symbols.s[0].type = C8_SYM_DB;

    TEST_ASSERT_EQUAL_INT(0, c8_resolve_labels(&symbols, &labels));
}

void test_c8_substitute_labels_WhereLabelListContainsAllLabels(void) {

    symbols.len        = 7;
    symbols.s[0].type  = C8_SYM_INSTRUCTION;
    symbols.s[1].type  = C8_SYM_LABEL;
    symbols.s[1].value = 1;
    symbols.s[2].type  = C8_SYM_LABEL_DEFINITION;
    symbols.s[2].value = 0;
    symbols.s[3].type  = C8_SYM_INSTRUCTION;
    symbols.s[4].type  = C8_SYM_LABEL_DEFINITION;
    symbols.s[4].value = 1;
    symbols.s[5].type  = C8_SYM_INSTRUCTION;
    symbols.s[6].type  = C8_SYM_LABEL;
    symbols.s[6].value = 0;

    labels.len         = 2;
    labels.l[0].byte   = 0x202;
    labels.l[1].byte   = 0x204;

    int r              = c8_substitute_labels(&symbols, &labels, &source);

    TEST_ASSERT_EQUAL_INT(0, r);
    TEST_ASSERT_EQUAL_INT(C8_SYM_INT12, symbols.s[1].type);
    TEST_ASSERT_EQUAL_INT(0x204, symbols.s[1].value);
    TEST_ASSERT_EQUAL_INT(C8_SYM_INT12, symbols.s[6].type);
    TEST_ASSERT_EQUAL_INT(0x202, symbols.s[6].value);
}

void test_c8_substitute_labels_WhereLabelListIsMissingLabels(void) {

    symbols.len        = 7;
    symbols.s[0].type  = C8_SYM_INSTRUCTION;
    symbols.s[1].type  = C8_SYM_LABEL;
    symbols.s[1].value = 1;
    symbols.s[2].type  = C8_SYM_LABEL_DEFINITION;
    symbols.s[2].value = 0;
    symbols.s[3].type  = C8_SYM_INSTRUCTION;
    symbols.s[4].type  = C8_SYM_LABEL_DEFINITION;
    symbols.s[4].value = 1;
    symbols.s[5].type  = C8_SYM_INSTRUCTION;
    symbols.s[6].type  = C8_SYM_LABEL;
    symbols.s[6].value = 0;

    symbols.s[1].ln    = 1;

    labels.len         = 1;
    labels.l[0].byte   = 0x202;

    int r              = c8_substitute_labels(&symbols, &labels, &source);

    TEST_ASSERT_EQUAL_INT(C8_SYNTAX_ERROR_EXCEPTION, r);
}

void test_c8_substitute_labels_WhereSymbolListIsEmpty(void) {
    labels.len       = 1;
    labels.l[0].byte = 0x202;

    int r            = c8_substitute_labels(&symbols, &labels, &source);

    TEST_ASSERT_EQUAL_INT(0, r);
}

void test_c8_substitute_labels_WhereSymbolListContainsNoLabels_WhereLabelListIsEmpty(void) {
    symbols.len       = 4;
    symbols.s[0].type = C8_SYM_INSTRUCTION;
    symbols.s[1].type = C8_SYM_INSTRUCTION;
    symbols.s[2].type = C8_SYM_INSTRUCTION;
    symbols.s[3].type = C8_SYM_DB;

    int r             = c8_substitute_labels(&symbols, &labels, &source);

    TEST_ASSERT_EQUAL_INT(0, r);
}
