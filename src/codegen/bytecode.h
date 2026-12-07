/*
 * bytecode.h - Bytecode instruction set, program image, and compiler
 *              from validated Nafiz-365 AST to executable bytecode + disassembly.
 */
#ifndef BYTECODE_H
#define BYTECODE_H

#include <stdbool.h>
#include "ast/ast.h"
#include "common.h"

typedef enum {
    BC_CONST,
    BC_POP,
    BC_DUP,
    BC_LOAD_GLOBAL,
    BC_STORE_GLOBAL,
    BC_LOAD_LOCAL,
    BC_STORE_LOCAL,
    BC_ADD,
    BC_ADD_STR,
    BC_SUB,
    BC_MUL,
    BC_DIV,
    BC_MOD,
    BC_NEG,
    BC_NOT,
    BC_EQ,
    BC_NE,
    BC_LT,
    BC_GT,
    BC_LE,
    BC_GE,
    BC_JMP,
    BC_JMP_IF_FALSE,
    BC_JMP_IF_TRUE,
    BC_CALL,
    BC_CALL_BUILTIN,
    BC_RET,
    BC_MAKE_ARRAY,
    BC_INDEX_GET,
    BC_INDEX_SET,
    BC_MAKE_STRUCT,
    BC_FIELD_GET,
    BC_FIELD_SET,
    BC_HALT
} OpCode;

typedef enum {
    BI_PRINT = 0,
    BI_LEN,
    BI_PUSH,
    BI_POP,
    BI_STR,
    BI_INT,
    BI_FLOAT
} BuiltinId;

typedef enum {
    CONST_INT,
    CONST_FLOAT,
    CONST_BOOL,
    CONST_STR
} ConstKind;

typedef struct {
    ConstKind kind;
    long int_val;
    double float_val;
    bool bool_val;
    char *str_val;
} Constant;

typedef struct {
    OpCode op;
    int a;
    int b;
    int line;
} Instruction;

typedef struct {
    char *name;
    int entry_ip;
    int arity;
    int local_count;
} FnInfo;

typedef struct {
    char *name;
    char **field_names;
    int field_count;
} StructInfo;

typedef struct {
    Instruction *code;
    int code_count;
    int code_cap;

    Constant *consts;
    int const_count;
    int const_cap;

    FnInfo *fns;
    int fn_count;
    int fn_cap;

    StructInfo *structs;
    int struct_count;
    int struct_cap;

    int global_count;
    int main_ip;

    StrList disasm;
} BytecodeProgram;

void bytecode_compile(Node *root, BytecodeProgram *out);
void bytecode_free(BytecodeProgram *prog);

#endif /* BYTECODE_H */
