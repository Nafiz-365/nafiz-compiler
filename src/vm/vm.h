/*
 * vm.h - Stack-based Bytecode Virtual Machine for Nafiz-365.
 */
#ifndef VM_H
#define VM_H

#include <stdbool.h>
#include "codegen/bytecode.h"
#include "common.h"

typedef enum {
    VAL_VOID,
    VAL_INT,
    VAL_FLOAT,
    VAL_BOOL,
    VAL_OBJ
} ValKind;

typedef enum {
    OBJ_STR,
    OBJ_ARRAY,
    OBJ_STRUCT
} ObjKind;

typedef struct Obj Obj;

typedef struct {
    ValKind kind;
    union {
        long i;
        double f;
        bool b;
        Obj *obj;
    } as;
} Value;

struct Obj {
    ObjKind kind;
    struct Obj *next;
    union {
        struct { char *chars; int len; } str;
        struct { Value *items; int len; int cap; } arr;
        struct { char *name; Value *fields; int count; } st;
    } as;
};

/*
 * Run a compiled BytecodeProgram.
 * Captured print() output is written into `out_stdout`.
 * Returns true on clean execution, false on runtime error (recorded in ErrorList).
 */
bool vm_execute(const BytecodeProgram *prog, StrBuf *out_stdout);

#endif /* VM_H */
