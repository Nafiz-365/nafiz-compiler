/*
 * vm.c - Stack-based Bytecode VM for Nafiz-365.
 *
 * Includes runtime safety guards (division by zero, out-of-bounds index,
 * empty pop, max call depth, max instruction steps) and captures stdout
 * cleanly for both CLI and Web IDE --json mode.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vm/vm.h"

#define STACK_MAX      4096
#define FRAMES_MAX     256
#define LOCALS_MAX     4096
#define MAX_STEPS      1000000

typedef struct {
    int return_ip;
    int base_local;
} CallFrame;

typedef struct {
    const BytecodeProgram *prog;
    Value stack[STACK_MAX];
    int sp;

    Value locals[LOCALS_MAX];
    int local_top;

    Value *globals;
    int global_count;

    CallFrame frames[FRAMES_MAX];
    int fp;

    Obj *objects;
    StrBuf *output;
} VM;

static Obj *alloc_obj(VM *vm, ObjKind kind)
{
    Obj *o = (Obj *)calloc(1, sizeof(Obj));
    if (!o) { fprintf(stderr, "fatal: out of memory\n"); exit(1); }
    o->kind = kind;
    o->next = vm->objects;
    vm->objects = o;
    return o;
}

static Value make_str_val(VM *vm, const char *s, int len)
{
    Obj *o = alloc_obj(vm, OBJ_STR);
    Value v;
    o->as.str.len = len;
    o->as.str.chars = (char *)malloc((size_t)len + 1);
    memcpy(o->as.str.chars, s, (size_t)len);
    o->as.str.chars[len] = '\0';
    v.kind = VAL_OBJ;
    v.as.obj = o;
    return v;
}

static void free_objects(VM *vm)
{
    Obj *o = vm->objects;
    while (o) {
        Obj *next = o->next;
        if (o->kind == OBJ_STR) free(o->as.str.chars);
        else if (o->kind == OBJ_ARRAY) free(o->as.arr.items);
        else if (o->kind == OBJ_STRUCT) free(o->as.st.fields);
        free(o);
        o = next;
    }
    vm->objects = NULL;
}

static bool runtime_err(int line, const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    error_report(PHASE_RUNTIME, line, "%s", buf);
    return false;
}

static void push(VM *vm, Value v)
{
    if (vm->sp >= STACK_MAX) {
        fprintf(stderr, "fatal: VM stack overflow\n");
        exit(1);
    }
    vm->stack[vm->sp++] = v;
}

static Value pop(VM *vm)
{
    if (vm->sp <= 0) {
        fprintf(stderr, "fatal: VM stack underflow\n");
        exit(1);
    }
    return vm->stack[--vm->sp];
}

static void format_value(Value v, StrBuf *sb)
{
    int i;
    if (v.kind == VAL_INT) {
        sb_appendf(sb, "%ld", v.as.i);
    } else if (v.kind == VAL_FLOAT) {
        sb_appendf(sb, "%g", v.as.f);
    } else if (v.kind == VAL_BOOL) {
        sb_append(sb, v.as.b ? "true" : "false");
    } else if (v.kind == VAL_VOID) {
        sb_append(sb, "void");
    } else if (v.kind == VAL_OBJ) {
        Obj *o = v.as.obj;
        if (o->kind == OBJ_STR) {
            sb_append(sb, o->as.str.chars);
        } else if (o->kind == OBJ_ARRAY) {
            sb_append_char(sb, '[');
            for (i = 0; i < o->as.arr.len; i++) {
                if (i > 0) sb_append(sb, ", ");
                if (o->as.arr.items[i].kind == VAL_OBJ &&
                    o->as.arr.items[i].as.obj->kind == OBJ_STR) {
                    sb_append_char(sb, '"');
                    format_value(o->as.arr.items[i], sb);
                    sb_append_char(sb, '"');
                } else {
                    format_value(o->as.arr.items[i], sb);
                }
            }
            sb_append_char(sb, ']');
        } else if (o->kind == OBJ_STRUCT) {
            sb_appendf(sb, "%s(", o->as.st.name);
            for (i = 0; i < o->as.st.count; i++) {
                if (i > 0) sb_append(sb, ", ");
                format_value(o->as.st.fields[i], sb);
            }
            sb_append_char(sb, ')');
        }
    }
}

static double as_double(Value v)
{
    return v.kind == VAL_FLOAT ? v.as.f : (double)v.as.i;
}

static bool values_equal(Value a, Value b)
{
    if (a.kind != b.kind) return false;
    switch (a.kind) {
    case VAL_INT:   return a.as.i == b.as.i;
    case VAL_FLOAT: return a.as.f == b.as.f;
    case VAL_BOOL:  return a.as.b == b.as.b;
    case VAL_VOID:  return true;
    case VAL_OBJ:
        if (a.as.obj == b.as.obj) return true;
        if (a.as.obj->kind == OBJ_STR && b.as.obj->kind == OBJ_STR)
            return strcmp(a.as.obj->as.str.chars, b.as.obj->as.str.chars) == 0;
        return false;
    }
    return false;
}

bool vm_execute(const BytecodeProgram *prog, StrBuf *out_stdout)
{
    VM vm;
    int ip = 0;
    long steps = 0;
    bool ok = true;

    memset(&vm, 0, sizeof(vm));
    vm.prog = prog;
    vm.output = out_stdout;
    vm.global_count = prog->global_count > 0 ? prog->global_count : 1;
    vm.globals = (Value *)calloc((size_t)vm.global_count, sizeof(Value));

    while (ip < prog->code_count) {
        const Instruction *in = &prog->code[ip++];
        if (++steps > MAX_STEPS) {
            ok = runtime_err(in->line, "execution step limit (%d) exceeded (possible infinite loop)",
                             MAX_STEPS);
            break;
        }

        switch (in->op) {
        case BC_CONST: {
            const Constant *k = &prog->consts[in->a];
            Value v;
            if (k->kind == CONST_INT)        { v.kind = VAL_INT;   v.as.i = k->int_val; }
            else if (k->kind == CONST_FLOAT) { v.kind = VAL_FLOAT; v.as.f = k->float_val; }
            else if (k->kind == CONST_BOOL)  { v.kind = VAL_BOOL;  v.as.b = k->bool_val; }
            else {
                v = make_str_val(&vm, k->str_val, (int)strlen(k->str_val));
            }
            push(&vm, v);
            break;
        }

        case BC_POP:
            pop(&vm);
            break;

        case BC_DUP: {
            Value v = vm.stack[vm.sp - 1];
            push(&vm, v);
            break;
        }

        case BC_LOAD_GLOBAL:
            push(&vm, vm.globals[in->a]);
            break;

        case BC_STORE_GLOBAL:
            vm.globals[in->a] = pop(&vm);
            break;

        case BC_LOAD_LOCAL: {
            int base = vm.fp > 0 ? vm.frames[vm.fp - 1].base_local : 0;
            push(&vm, vm.locals[base + in->a]);
            break;
        }

        case BC_STORE_LOCAL: {
            int base = vm.fp > 0 ? vm.frames[vm.fp - 1].base_local : 0;
            vm.locals[base + in->a] = pop(&vm);
            break;
        }

        case BC_ADD: {
            Value b = pop(&vm), a = pop(&vm), r;
            if (a.kind == VAL_FLOAT || b.kind == VAL_FLOAT) {
                r.kind = VAL_FLOAT;
                r.as.f = as_double(a) + as_double(b);
            } else {
                r.kind = VAL_INT;
                r.as.i = a.as.i + b.as.i;
            }
            push(&vm, r);
            break;
        }

        case BC_ADD_STR: {
            Value b = pop(&vm), a = pop(&vm);
            const char *sa = a.as.obj->as.str.chars;
            const char *sb = b.as.obj->as.str.chars;
            int la = a.as.obj->as.str.len;
            int lb = b.as.obj->as.str.len;
            char *buf = (char *)malloc((size_t)(la + lb + 1));
            memcpy(buf, sa, (size_t)la);
            memcpy(buf + la, sb, (size_t)lb);
            buf[la + lb] = '\0';
            push(&vm, make_str_val(&vm, buf, la + lb));
            free(buf);
            break;
        }

        case BC_SUB: {
            Value b = pop(&vm), a = pop(&vm), r;
            if (a.kind == VAL_FLOAT || b.kind == VAL_FLOAT) {
                r.kind = VAL_FLOAT;
                r.as.f = as_double(a) - as_double(b);
            } else {
                r.kind = VAL_INT;
                r.as.i = a.as.i - b.as.i;
            }
            push(&vm, r);
            break;
        }

        case BC_MUL: {
            Value b = pop(&vm), a = pop(&vm), r;
            if (a.kind == VAL_FLOAT || b.kind == VAL_FLOAT) {
                r.kind = VAL_FLOAT;
                r.as.f = as_double(a) * as_double(b);
            } else {
                r.kind = VAL_INT;
                r.as.i = a.as.i * b.as.i;
            }
            push(&vm, r);
            break;
        }

        case BC_DIV: {
            Value b = pop(&vm), a = pop(&vm), r;
            if ((b.kind == VAL_INT && b.as.i == 0) ||
                (b.kind == VAL_FLOAT && b.as.f == 0.0)) {
                ok = runtime_err(in->line, "division by zero");
                goto done;
            }
            if (a.kind == VAL_FLOAT || b.kind == VAL_FLOAT) {
                r.kind = VAL_FLOAT;
                r.as.f = as_double(a) / as_double(b);
            } else {
                r.kind = VAL_INT;
                r.as.i = a.as.i / b.as.i;
            }
            push(&vm, r);
            break;
        }

        case BC_MOD: {
            Value b = pop(&vm), a = pop(&vm), r;
            if (b.as.i == 0) {
                ok = runtime_err(in->line, "modulo by zero");
                goto done;
            }
            r.kind = VAL_INT;
            r.as.i = a.as.i % b.as.i;
            push(&vm, r);
            break;
        }

        case BC_NEG: {
            Value a = pop(&vm), r;
            if (a.kind == VAL_FLOAT) { r.kind = VAL_FLOAT; r.as.f = -a.as.f; }
            else                     { r.kind = VAL_INT;   r.as.i = -a.as.i; }
            push(&vm, r);
            break;
        }

        case BC_NOT: {
            Value a = pop(&vm), r;
            r.kind = VAL_BOOL;
            r.as.b = !a.as.b;
            push(&vm, r);
            break;
        }

        case BC_EQ: {
            Value b = pop(&vm), a = pop(&vm), r;
            r.kind = VAL_BOOL;
            r.as.b = values_equal(a, b);
            push(&vm, r);
            break;
        }

        case BC_NE: {
            Value b = pop(&vm), a = pop(&vm), r;
            r.kind = VAL_BOOL;
            r.as.b = !values_equal(a, b);
            push(&vm, r);
            break;
        }

        case BC_LT: case BC_GT: case BC_LE: case BC_GE: {
            Value b = pop(&vm), a = pop(&vm), r;
            double da = as_double(a), db = as_double(b);
            r.kind = VAL_BOOL;
            if (in->op == BC_LT)      r.as.b = da < db;
            else if (in->op == BC_GT) r.as.b = da > db;
            else if (in->op == BC_LE) r.as.b = da <= db;
            else                      r.as.b = da >= db;
            push(&vm, r);
            break;
        }

        case BC_JMP:
            ip = in->a;
            break;

        case BC_JMP_IF_FALSE:
            if (!pop(&vm).as.b)
                ip = in->a;
            break;

        case BC_JMP_IF_TRUE:
            if (pop(&vm).as.b)
                ip = in->a;
            break;

        case BC_CALL: {
            const FnInfo *fn = &prog->fns[in->a];
            int i;
            if (vm.fp >= FRAMES_MAX) {
                ok = runtime_err(in->line, "call stack overflow (max depth %d)", FRAMES_MAX);
                goto done;
            }
            if (vm.local_top + fn->local_count > LOCALS_MAX) {
                ok = runtime_err(in->line, "local variable space exhausted");
                goto done;
            }
            vm.frames[vm.fp].return_ip = ip;
            vm.frames[vm.fp].base_local = vm.local_top;
            for (i = in->b - 1; i >= 0; i--)
                vm.locals[vm.local_top + i] = pop(&vm);
            vm.local_top += fn->local_count;
            vm.fp++;
            ip = fn->entry_ip;
            break;
        }

        case BC_CALL_BUILTIN: {
            BuiltinId bi = (BuiltinId)in->a;
            int argc = in->b;
            int i;

            if (bi == BI_PRINT) {
                Value args[64];
                int n = argc < 64 ? argc : 64;
                for (i = n - 1; i >= 0; i--)
                    args[i] = pop(&vm);
                for (i = 0; i < n; i++) {
                    if (i > 0) sb_append_char(vm.output, ' ');
                    format_value(args[i], vm.output);
                }
                sb_append_char(vm.output, '\n');
                push(&vm, (Value){ .kind = VAL_VOID });
            } else if (bi == BI_LEN) {
                Value v = pop(&vm);
                Obj *o = v.as.obj;
                long len = (o->kind == OBJ_STR) ? o->as.str.len : o->as.arr.len;
                Value r = { .kind = VAL_INT };
                r.as.i = len;
                push(&vm, r);
            } else if (bi == BI_PUSH) {
                Value val = pop(&vm);
                Value arrv = pop(&vm);
                Obj *o = arrv.as.obj;
                if (o->as.arr.len == o->as.arr.cap) {
                    o->as.arr.cap = o->as.arr.cap ? o->as.arr.cap * 2 : 8;
                    o->as.arr.items = (Value *)realloc(o->as.arr.items,
                                                       sizeof(Value) * o->as.arr.cap);
                }
                o->as.arr.items[o->as.arr.len++] = val;
                push(&vm, (Value){ .kind = VAL_VOID });
            } else if (bi == BI_POP) {
                Value arrv = pop(&vm);
                Obj *o = arrv.as.obj;
                if (o->as.arr.len == 0) {
                    ok = runtime_err(in->line, "cannot pop from empty array");
                    goto done;
                }
                push(&vm, o->as.arr.items[--o->as.arr.len]);
            } else if (bi == BI_STR) {
                Value v = pop(&vm);
                StrBuf tmp;
                sb_init(&tmp);
                format_value(v, &tmp);
                push(&vm, make_str_val(&vm, tmp.data, (int)tmp.len));
                sb_free(&tmp);
            } else if (bi == BI_INT) {
                Value v = pop(&vm);
                Value r = { .kind = VAL_INT };
                if (v.kind == VAL_INT) r.as.i = v.as.i;
                else if (v.kind == VAL_FLOAT) r.as.i = (long)v.as.f;
                else if (v.kind == VAL_BOOL) r.as.i = v.as.b ? 1 : 0;
                else if (v.kind == VAL_OBJ && v.as.obj->kind == OBJ_STR) {
                    char *end = NULL;
                    long parsed = strtol(v.as.obj->as.str.chars, &end, 10);
                    if (end == v.as.obj->as.str.chars || *end != '\0') {
                        ok = runtime_err(in->line, "cannot parse '%s' as int",
                                         v.as.obj->as.str.chars);
                        goto done;
                    }
                    r.as.i = parsed;
                }
                push(&vm, r);
            } else if (bi == BI_FLOAT) {
                Value v = pop(&vm);
                Value r = { .kind = VAL_FLOAT };
                if (v.kind == VAL_FLOAT) r.as.f = v.as.f;
                else if (v.kind == VAL_INT) r.as.f = (double)v.as.i;
                else if (v.kind == VAL_OBJ && v.as.obj->kind == OBJ_STR) {
                    char *end = NULL;
                    double parsed = strtod(v.as.obj->as.str.chars, &end);
                    if (end == v.as.obj->as.str.chars || *end != '\0') {
                        ok = runtime_err(in->line, "cannot parse '%s' as float",
                                         v.as.obj->as.str.chars);
                        goto done;
                    }
                    r.as.f = parsed;
                }
                push(&vm, r);
            }
            break;
        }

        case BC_RET: {
            Value ret = pop(&vm);
            if (vm.fp == 0)
                goto done;
            vm.fp--;
            vm.local_top = vm.frames[vm.fp].base_local;
            ip = vm.frames[vm.fp].return_ip;
            push(&vm, ret);
            break;
        }

        case BC_MAKE_ARRAY: {
            int count = in->a;
            int i;
            Obj *o = alloc_obj(&vm, OBJ_ARRAY);
            Value v;
            o->as.arr.len = count;
            o->as.arr.cap = count > 4 ? count : 4;
            o->as.arr.items = (Value *)calloc((size_t)o->as.arr.cap, sizeof(Value));
            for (i = count - 1; i >= 0; i--)
                o->as.arr.items[i] = pop(&vm);
            v.kind = VAL_OBJ;
            v.as.obj = o;
            push(&vm, v);
            break;
        }

        case BC_INDEX_GET: {
            Value idx = pop(&vm);
            Value target = pop(&vm);
            Obj *o = target.as.obj;
            long k = idx.as.i;
            if (o->kind == OBJ_ARRAY) {
                if (k < 0 || k >= o->as.arr.len) {
                    ok = runtime_err(in->line, "array index %ld out of bounds (len %d)",
                                     k, o->as.arr.len);
                    goto done;
                }
                push(&vm, o->as.arr.items[k]);
            } else if (o->kind == OBJ_STR) {
                if (k < 0 || k >= o->as.str.len) {
                    ok = runtime_err(in->line, "string index %ld out of bounds (len %d)",
                                     k, o->as.str.len);
                    goto done;
                }
                push(&vm, make_str_val(&vm, &o->as.str.chars[k], 1));
            }
            break;
        }

        case BC_INDEX_SET: {
            Value val = pop(&vm);
            Value idx = pop(&vm);
            Value target = pop(&vm);
            Obj *o = target.as.obj;
            long k = idx.as.i;
            if (k < 0 || k >= o->as.arr.len) {
                ok = runtime_err(in->line, "array index %ld out of bounds (len %d)",
                                 k, o->as.arr.len);
                goto done;
            }
            o->as.arr.items[k] = val;
            break;
        }

        case BC_MAKE_STRUCT: {
            const StructInfo *si = &prog->structs[in->a];
            int count = in->b;
            int i;
            Obj *o = alloc_obj(&vm, OBJ_STRUCT);
            Value v;
            o->as.st.name = si->name;
            o->as.st.count = count;
            o->as.st.fields = (Value *)calloc((size_t)(count ? count : 1), sizeof(Value));
            for (i = count - 1; i >= 0; i--)
                o->as.st.fields[i] = pop(&vm);
            v.kind = VAL_OBJ;
            v.as.obj = o;
            push(&vm, v);
            break;
        }

        case BC_FIELD_GET: {
            Value target = pop(&vm);
            push(&vm, target.as.obj->as.st.fields[in->a]);
            break;
        }

        case BC_FIELD_SET: {
            Value val = pop(&vm);
            Value target = pop(&vm);
            target.as.obj->as.st.fields[in->a] = val;
            break;
        }

        case BC_HALT:
            goto done;
        }
    }

done:
    free(vm.globals);
    free_objects(&vm);
    return ok;
}
