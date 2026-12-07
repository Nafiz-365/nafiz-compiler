/*
 * bytecode.c - Compiles a semantically validated Nafiz-365 AST into stack-VM
 *              bytecode and human-readable disassembly lines.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "codegen/bytecode.h"

#define MAX_LOOP_PATCHES 128

typedef struct VarBinding {
    char *name;
    int slot;
    bool is_local;
    struct VarBinding *next;
} VarBinding;

typedef struct CGScope {
    VarBinding *vars;
    struct CGScope *prev;
} CGScope;

typedef struct LoopCtx {
    int continue_target;   /* -1 when forward-patched (for loops) */
    int break_jumps[MAX_LOOP_PATCHES];
    int break_count;
    int continue_jumps[MAX_LOOP_PATCHES];
    int continue_count;
    struct LoopCtx *prev;
} LoopCtx;

typedef struct {
    BytecodeProgram *prog;
    CGScope *scope;
    LoopCtx *loop;
    bool in_fn;
    int local_count;
    int hidden_seq;
} Compiler;

/* ------------------------------------------------------------------ */
/* Low-level emission & constant pool                                  */
/* ------------------------------------------------------------------ */
static int emit(Compiler *c, OpCode op, int a, int b, int line)
{
    BytecodeProgram *p = c->prog;
    if (p->code_count == p->code_cap) {
        p->code_cap = p->code_cap ? p->code_cap * 2 : 128;
        p->code = (Instruction *)realloc(p->code,
                                         sizeof(Instruction) * p->code_cap);
        if (!p->code) { fprintf(stderr, "fatal: out of memory\n"); exit(1); }
    }
    p->code[p->code_count].op = op;
    p->code[p->code_count].a = a;
    p->code[p->code_count].b = b;
    p->code[p->code_count].line = line;
    return p->code_count++;
}

static int emit_jump(Compiler *c, OpCode op, int line)
{
    return emit(c, op, -1, 0, line);
}

static void patch_jump(Compiler *c, int instr_idx, int target_ip)
{
    c->prog->code[instr_idx].a = target_ip;
}

static int add_const_int(Compiler *c, long v)
{
    BytecodeProgram *p = c->prog;
    int i;
    for (i = 0; i < p->const_count; i++) {
        if (p->consts[i].kind == CONST_INT && p->consts[i].int_val == v)
            return i;
    }
    if (p->const_count == p->const_cap) {
        p->const_cap = p->const_cap ? p->const_cap * 2 : 32;
        p->consts = (Constant *)realloc(p->consts, sizeof(Constant) * p->const_cap);
    }
    p->consts[p->const_count] = (Constant){ CONST_INT, v, 0.0, false, NULL };
    return p->const_count++;
}

static int add_const_float(Compiler *c, double v)
{
    BytecodeProgram *p = c->prog;
    int i;
    for (i = 0; i < p->const_count; i++) {
        if (p->consts[i].kind == CONST_FLOAT && p->consts[i].float_val == v)
            return i;
    }
    if (p->const_count == p->const_cap) {
        p->const_cap = p->const_cap ? p->const_cap * 2 : 32;
        p->consts = (Constant *)realloc(p->consts, sizeof(Constant) * p->const_cap);
    }
    p->consts[p->const_count] = (Constant){ CONST_FLOAT, 0, v, false, NULL };
    return p->const_count++;
}

static int add_const_bool(Compiler *c, bool v)
{
    BytecodeProgram *p = c->prog;
    int i;
    for (i = 0; i < p->const_count; i++) {
        if (p->consts[i].kind == CONST_BOOL && p->consts[i].bool_val == v)
            return i;
    }
    if (p->const_count == p->const_cap) {
        p->const_cap = p->const_cap ? p->const_cap * 2 : 32;
        p->consts = (Constant *)realloc(p->consts, sizeof(Constant) * p->const_cap);
    }
    p->consts[p->const_count] = (Constant){ CONST_BOOL, 0, 0.0, v, NULL };
    return p->const_count++;
}

static int add_const_str(Compiler *c, const char *s)
{
    BytecodeProgram *p = c->prog;
    int i;
    for (i = 0; i < p->const_count; i++) {
        if (p->consts[i].kind == CONST_STR && strcmp(p->consts[i].str_val, s) == 0)
            return i;
    }
    if (p->const_count == p->const_cap) {
        p->const_cap = p->const_cap ? p->const_cap * 2 : 32;
        p->consts = (Constant *)realloc(p->consts, sizeof(Constant) * p->const_cap);
    }
    p->consts[p->const_count] = (Constant){ CONST_STR, 0, 0.0, false, xstrdup(s) };
    return p->const_count++;
}

/* ------------------------------------------------------------------ */
/* Variable scopes                                                     */
/* ------------------------------------------------------------------ */
static void enter_cg_scope(Compiler *c)
{
    CGScope *s = (CGScope *)calloc(1, sizeof(CGScope));
    s->prev = c->scope;
    c->scope = s;
}

static void exit_cg_scope(Compiler *c)
{
    CGScope *s = c->scope;
    VarBinding *v;
    if (!s) return;
    v = s->vars;
    while (v) {
        VarBinding *vn = v->next;
        free(v->name);
        free(v);
        v = vn;
    }
    c->scope = s->prev;
    free(s);
}

static int alloc_var(Compiler *c, const char *name, bool *out_local)
{
    VarBinding *b = (VarBinding *)calloc(1, sizeof(VarBinding));
    b->name = xstrdup(name);
    b->is_local = c->in_fn;
    b->slot = c->in_fn ? c->local_count++ : c->prog->global_count++;
    b->next = c->scope->vars;
    c->scope->vars = b;
    if (out_local) *out_local = b->is_local;
    return b->slot;
}

static int alloc_hidden(Compiler *c, bool *out_local)
{
    char buf[32];
    snprintf(buf, sizeof buf, "$tmp_%d", ++c->hidden_seq);
    return alloc_var(c, buf, out_local);
}

static VarBinding *lookup_var(Compiler *c, const char *name)
{
    CGScope *s;
    for (s = c->scope; s; s = s->prev) {
        VarBinding *v;
        for (v = s->vars; v; v = v->next) {
            if (strcmp(v->name, name) == 0)
                return v;
        }
    }
    return NULL;
}

static int find_fn(const BytecodeProgram *p, const char *name)
{
    int i;
    for (i = 0; i < p->fn_count; i++)
        if (strcmp(p->fns[i].name, name) == 0)
            return i;
    return -1;
}

static int find_struct(const BytecodeProgram *p, const char *name)
{
    int i;
    for (i = 0; i < p->struct_count; i++)
        if (strcmp(p->structs[i].name, name) == 0)
            return i;
    return -1;
}

static int find_field_idx(const BytecodeProgram *p, const char *sname, const char *fname)
{
    int si = find_struct(p, sname);
    int i;
    if (si < 0) return 0;
    for (i = 0; i < p->structs[si].field_count; i++) {
        if (strcmp(p->structs[si].field_names[i], fname) == 0)
            return i;
    }
    return 0;
}

static bool lookup_builtin(const char *name, BuiltinId *out_id)
{
    if (strcmp(name, "print") == 0) { *out_id = BI_PRINT; return true; }
    if (strcmp(name, "len") == 0)   { *out_id = BI_LEN;   return true; }
    if (strcmp(name, "push") == 0)  { *out_id = BI_PUSH;  return true; }
    if (strcmp(name, "pop") == 0)   { *out_id = BI_POP;   return true; }
    if (strcmp(name, "str") == 0)   { *out_id = BI_STR;   return true; }
    if (strcmp(name, "int") == 0)   { *out_id = BI_INT;   return true; }
    if (strcmp(name, "float") == 0) { *out_id = BI_FLOAT; return true; }
    return false;
}

/* ------------------------------------------------------------------ */
/* Expressions & Statements                                            */
/* ------------------------------------------------------------------ */
static void gen_expr(Compiler *c, Node *n);
static void gen_stmt(Compiler *c, Node *n);

static void gen_expr(Compiler *c, Node *n)
{
    int i;
    if (!n) return;

    switch (n->kind) {
    case NODE_INT_LIT:
        emit(c, BC_CONST, add_const_int(c, n->int_val), 0, n->line);
        break;
    case NODE_FLOAT_LIT:
        emit(c, BC_CONST, add_const_float(c, n->float_val), 0, n->line);
        break;
    case NODE_BOOL_LIT:
        emit(c, BC_CONST, add_const_bool(c, n->bool_val), 0, n->line);
        break;
    case NODE_STR_LIT:
        emit(c, BC_CONST, add_const_str(c, n->str_val), 0, n->line);
        break;

    case NODE_VAR_REF: {
        VarBinding *v = lookup_var(c, n->name);
        emit(c, v->is_local ? BC_LOAD_LOCAL : BC_LOAD_GLOBAL, v->slot, 0, n->line);
        break;
    }

    case NODE_ARRAY_LIT:
        for (i = 0; i < n->item_count; i++)
            gen_expr(c, n->items[i]);
        emit(c, BC_MAKE_ARRAY, n->item_count, 0, n->line);
        break;

    case NODE_UNOP:
        gen_expr(c, n->left);
        emit(c, n->op == OP_NOT ? BC_NOT : BC_NEG, 0, 0, n->line);
        break;

    case NODE_BINOP:
        if (n->op == OP_AND) {
            int j_end;
            gen_expr(c, n->left);
            emit(c, BC_DUP, 0, 0, n->line);
            j_end = emit_jump(c, BC_JMP_IF_FALSE, n->line);
            emit(c, BC_POP, 0, 0, n->line);
            gen_expr(c, n->right);
            patch_jump(c, j_end, c->prog->code_count);
        } else if (n->op == OP_OR) {
            int j_end;
            gen_expr(c, n->left);
            emit(c, BC_DUP, 0, 0, n->line);
            j_end = emit_jump(c, BC_JMP_IF_TRUE, n->line);
            emit(c, BC_POP, 0, 0, n->line);
            gen_expr(c, n->right);
            patch_jump(c, j_end, c->prog->code_count);
        } else {
            gen_expr(c, n->left);
            gen_expr(c, n->right);
            switch (n->op) {
            case OP_ADD:
                if (n->inferred_type && n->inferred_type->kind == TY_STR)
                    emit(c, BC_ADD_STR, 0, 0, n->line);
                else
                    emit(c, BC_ADD, 0, 0, n->line);
                break;
            case OP_SUB:     emit(c, BC_SUB, 0, 0, n->line); break;
            case OP_MUL:     emit(c, BC_MUL, 0, 0, n->line); break;
            case OP_DIV:     emit(c, BC_DIV, 0, 0, n->line); break;
            case OP_MOD:     emit(c, BC_MOD, 0, 0, n->line); break;
            case OP_EQ:      emit(c, BC_EQ,  0, 0, n->line); break;
            case OP_NE:      emit(c, BC_NE,  0, 0, n->line); break;
            case OP_LT:      emit(c, BC_LT,  0, 0, n->line); break;
            case OP_GT:      emit(c, BC_GT,  0, 0, n->line); break;
            case OP_LE:      emit(c, BC_LE,  0, 0, n->line); break;
            case OP_GE:      emit(c, BC_GE,  0, 0, n->line); break;
            default: break;
            }
        }
        break;

    case NODE_CALL: {
        BuiltinId bi;
        for (i = 0; i < n->item_count; i++)
            gen_expr(c, n->items[i]);
        if (lookup_builtin(n->name, &bi)) {
            emit(c, BC_CALL_BUILTIN, (int)bi, n->item_count, n->line);
        } else {
            int si = find_struct(c->prog, n->name);
            if (si >= 0) {
                emit(c, BC_MAKE_STRUCT, si, n->item_count, n->line);
            } else {
                int fi = find_fn(c->prog, n->name);
                emit(c, BC_CALL, fi, n->item_count, n->line);
            }
        }
        break;
    }

    case NODE_INDEX:
        gen_expr(c, n->left);
        gen_expr(c, n->right);
        emit(c, BC_INDEX_GET, 0, 0, n->line);
        break;

    case NODE_FIELD: {
        int fidx = find_field_idx(c->prog,
                                  n->left->inferred_type->struct_name,
                                  n->name);
        gen_expr(c, n->left);
        emit(c, BC_FIELD_GET, fidx, 0, n->line);
        break;
    }

    default:
        break;
    }
}

static void gen_block(Compiler *c, Node *blk)
{
    int i;
    if (!blk) return;
    enter_cg_scope(c);
    for (i = 0; i < blk->item_count; i++)
        gen_stmt(c, blk->items[i]);
    exit_cg_scope(c);
}

static void patch_loop_jumps(Compiler *c, LoopCtx *ctx, int cont_ip, int break_ip)
{
    int i;
    for (i = 0; i < ctx->continue_count; i++)
        patch_jump(c, ctx->continue_jumps[i], cont_ip);
    for (i = 0; i < ctx->break_count; i++)
        patch_jump(c, ctx->break_jumps[i], break_ip);
}

static void gen_stmt(Compiler *c, Node *n)
{
    if (!n) return;

    switch (n->kind) {
    case NODE_VAR_DECL: {
        bool is_loc = false;
        int slot = alloc_var(c, n->name, &is_loc);
        gen_expr(c, n->init);
        emit(c, is_loc ? BC_STORE_LOCAL : BC_STORE_GLOBAL, slot, 0, n->line);
        break;
    }

    case NODE_ASSIGN:
        if (n->target->kind == NODE_VAR_REF) {
            VarBinding *v = lookup_var(c, n->target->name);
            gen_expr(c, n->value);
            emit(c, v->is_local ? BC_STORE_LOCAL : BC_STORE_GLOBAL, v->slot, 0, n->line);
        } else if (n->target->kind == NODE_INDEX) {
            gen_expr(c, n->target->left);
            gen_expr(c, n->target->right);
            gen_expr(c, n->value);
            emit(c, BC_INDEX_SET, 0, 0, n->line);
        } else if (n->target->kind == NODE_FIELD) {
            int fidx = find_field_idx(c->prog,
                                      n->target->left->inferred_type->struct_name,
                                      n->target->name);
            gen_expr(c, n->target->left);
            gen_expr(c, n->value);
            emit(c, BC_FIELD_SET, fidx, 0, n->line);
        }
        break;

    case NODE_EXPR_STMT:
        gen_expr(c, n->value);
        emit(c, BC_POP, 0, 0, n->line);
        break;

    case NODE_IF: {
        int j_false, j_end;
        gen_expr(c, n->cond);
        j_false = emit_jump(c, BC_JMP_IF_FALSE, n->line);
        gen_block(c, n->then_b);
        if (n->else_b) {
            j_end = emit_jump(c, BC_JMP, n->line);
            patch_jump(c, j_false, c->prog->code_count);
            if (n->else_b->kind == NODE_IF)
                gen_stmt(c, n->else_b);
            else
                gen_block(c, n->else_b);
            patch_jump(c, j_end, c->prog->code_count);
        } else {
            patch_jump(c, j_false, c->prog->code_count);
        }
        break;
    }

    case NODE_WHILE: {
        LoopCtx ctx;
        int cond_ip = c->prog->code_count;
        int j_false;

        memset(&ctx, 0, sizeof(ctx));
        ctx.continue_target = cond_ip;
        ctx.prev = c->loop;
        c->loop = &ctx;

        gen_expr(c, n->cond);
        j_false = emit_jump(c, BC_JMP_IF_FALSE, n->line);
        gen_block(c, n->body);
        emit(c, BC_JMP, cond_ip, 0, n->line);

        patch_jump(c, j_false, c->prog->code_count);
        patch_loop_jumps(c, &ctx, cond_ip, c->prog->code_count);
        c->loop = ctx.prev;
        break;
    }

    case NODE_FOR: {
        LoopCtx ctx;
        bool v_loc = false, e_loc = false;
        int var_slot, end_slot, iter_slot, idx_slot;
        int cond_ip, j_false, cont_ip;

        memset(&ctx, 0, sizeof(ctx));
        ctx.continue_target = -1;
        ctx.prev = c->loop;
        c->loop = &ctx;

        enter_cg_scope(c);
        var_slot = alloc_var(c, n->name, &v_loc);

        if (n->iter && n->iter->kind == NODE_RANGE) {
            end_slot = alloc_hidden(c, &e_loc);
            gen_expr(c, n->iter->left);
            emit(c, v_loc ? BC_STORE_LOCAL : BC_STORE_GLOBAL, var_slot, 0, n->line);
            gen_expr(c, n->iter->right);
            emit(c, e_loc ? BC_STORE_LOCAL : BC_STORE_GLOBAL, end_slot, 0, n->line);

            cond_ip = c->prog->code_count;
            emit(c, v_loc ? BC_LOAD_LOCAL : BC_LOAD_GLOBAL, var_slot, 0, n->line);
            emit(c, e_loc ? BC_LOAD_LOCAL : BC_LOAD_GLOBAL, end_slot, 0, n->line);
            emit(c, BC_LT, 0, 0, n->line);
            j_false = emit_jump(c, BC_JMP_IF_FALSE, n->line);

            gen_block(c, n->body);

            cont_ip = c->prog->code_count;
            emit(c, v_loc ? BC_LOAD_LOCAL : BC_LOAD_GLOBAL, var_slot, 0, n->line);
            emit(c, BC_CONST, add_const_int(c, 1), 0, n->line);
            emit(c, BC_ADD, 0, 0, n->line);
            emit(c, v_loc ? BC_STORE_LOCAL : BC_STORE_GLOBAL, var_slot, 0, n->line);
            emit(c, BC_JMP, cond_ip, 0, n->line);
        } else {
            bool i_loc = false;
            iter_slot = alloc_hidden(c, &e_loc);
            idx_slot  = alloc_hidden(c, &i_loc);

            gen_expr(c, n->iter);
            emit(c, e_loc ? BC_STORE_LOCAL : BC_STORE_GLOBAL, iter_slot, 0, n->line);
            emit(c, BC_CONST, add_const_int(c, 0), 0, n->line);
            emit(c, i_loc ? BC_STORE_LOCAL : BC_STORE_GLOBAL, idx_slot, 0, n->line);

            cond_ip = c->prog->code_count;
            emit(c, i_loc ? BC_LOAD_LOCAL : BC_LOAD_GLOBAL, idx_slot, 0, n->line);
            emit(c, e_loc ? BC_LOAD_LOCAL : BC_LOAD_GLOBAL, iter_slot, 0, n->line);
            emit(c, BC_CALL_BUILTIN, (int)BI_LEN, 1, n->line);
            emit(c, BC_LT, 0, 0, n->line);
            j_false = emit_jump(c, BC_JMP_IF_FALSE, n->line);

            emit(c, e_loc ? BC_LOAD_LOCAL : BC_LOAD_GLOBAL, iter_slot, 0, n->line);
            emit(c, i_loc ? BC_LOAD_LOCAL : BC_LOAD_GLOBAL, idx_slot, 0, n->line);
            emit(c, BC_INDEX_GET, 0, 0, n->line);
            emit(c, v_loc ? BC_STORE_LOCAL : BC_STORE_GLOBAL, var_slot, 0, n->line);

            gen_block(c, n->body);

            cont_ip = c->prog->code_count;
            emit(c, i_loc ? BC_LOAD_LOCAL : BC_LOAD_GLOBAL, idx_slot, 0, n->line);
            emit(c, BC_CONST, add_const_int(c, 1), 0, n->line);
            emit(c, BC_ADD, 0, 0, n->line);
            emit(c, i_loc ? BC_STORE_LOCAL : BC_STORE_GLOBAL, idx_slot, 0, n->line);
            emit(c, BC_JMP, cond_ip, 0, n->line);
        }

        patch_jump(c, j_false, c->prog->code_count);
        patch_loop_jumps(c, &ctx, cont_ip, c->prog->code_count);
        exit_cg_scope(c);
        c->loop = ctx.prev;
        break;
    }

    case NODE_BREAK:
        if (c->loop && c->loop->break_count < MAX_LOOP_PATCHES)
            c->loop->break_jumps[c->loop->break_count++] = emit_jump(c, BC_JMP, n->line);
        break;

    case NODE_CONTINUE:
        if (c->loop) {
            if (c->loop->continue_target >= 0) {
                emit(c, BC_JMP, c->loop->continue_target, 0, n->line);
            } else if (c->loop->continue_count < MAX_LOOP_PATCHES) {
                c->loop->continue_jumps[c->loop->continue_count++] =
                    emit_jump(c, BC_JMP, n->line);
            }
        }
        break;

    case NODE_RETURN:
        if (n->value)
            gen_expr(c, n->value);
        else
            emit(c, BC_CONST, add_const_bool(c, false), 0, n->line); /* void sentinel */
        emit(c, BC_RET, n->value ? 1 : 0, 0, n->line);
        break;

    case NODE_BLOCK:
        gen_block(c, n);
        break;

    case NODE_FN_DECL:
    case NODE_STRUCT_DECL:
        break;

    default:
        break;
    }
}

/* ------------------------------------------------------------------ */
/* Disassembler                                                        */
/* ------------------------------------------------------------------ */
static const char *builtin_name(BuiltinId id)
{
    switch (id) {
    case BI_PRINT: return "print";
    case BI_LEN:   return "len";
    case BI_PUSH:  return "push";
    case BI_POP:   return "pop";
    case BI_STR:   return "str";
    case BI_INT:   return "int";
    case BI_FLOAT: return "float";
    }
    return "builtin";
}

static void build_disasm(BytecodeProgram *p)
{
    int i, f;
    char buf[256];

    sl_reset(&p->disasm);
    for (i = 0; i < p->code_count; i++) {
        const Instruction *in = &p->code[i];
        for (f = 0; f < p->fn_count; f++) {
            if (p->fns[f].entry_ip == i) {
                snprintf(buf, sizeof buf, "fn %s:", p->fns[f].name);
                sl_push(&p->disasm, buf);
            }
        }
        if (p->main_ip == i && p->fn_count > 0) {
            sl_push(&p->disasm, "main:");
        }

        switch (in->op) {
        case BC_CONST: {
            const Constant *k = &p->consts[in->a];
            if (k->kind == CONST_INT)
                snprintf(buf, sizeof buf, "%04d: CONST %ld", i, k->int_val);
            else if (k->kind == CONST_FLOAT)
                snprintf(buf, sizeof buf, "%04d: CONST %g", i, k->float_val);
            else if (k->kind == CONST_BOOL)
                snprintf(buf, sizeof buf, "%04d: CONST %s", i, k->bool_val ? "true" : "false");
            else
                snprintf(buf, sizeof buf, "%04d: CONST \"%s\"", i, k->str_val);
            break;
        }
        case BC_POP:          snprintf(buf, sizeof buf, "%04d: POP", i); break;
        case BC_DUP:          snprintf(buf, sizeof buf, "%04d: DUP", i); break;
        case BC_LOAD_GLOBAL:  snprintf(buf, sizeof buf, "%04d: LOAD_G #%d", i, in->a); break;
        case BC_STORE_GLOBAL: snprintf(buf, sizeof buf, "%04d: STORE_G #%d", i, in->a); break;
        case BC_LOAD_LOCAL:   snprintf(buf, sizeof buf, "%04d: LOAD_L #%d", i, in->a); break;
        case BC_STORE_LOCAL:  snprintf(buf, sizeof buf, "%04d: STORE_L #%d", i, in->a); break;
        case BC_ADD:          snprintf(buf, sizeof buf, "%04d: ADD", i); break;
        case BC_ADD_STR:      snprintf(buf, sizeof buf, "%04d: ADD_STR", i); break;
        case BC_SUB:          snprintf(buf, sizeof buf, "%04d: SUB", i); break;
        case BC_MUL:          snprintf(buf, sizeof buf, "%04d: MUL", i); break;
        case BC_DIV:          snprintf(buf, sizeof buf, "%04d: DIV", i); break;
        case BC_MOD:          snprintf(buf, sizeof buf, "%04d: MOD", i); break;
        case BC_NEG:          snprintf(buf, sizeof buf, "%04d: NEG", i); break;
        case BC_NOT:          snprintf(buf, sizeof buf, "%04d: NOT", i); break;
        case BC_EQ:           snprintf(buf, sizeof buf, "%04d: EQ", i); break;
        case BC_NE:           snprintf(buf, sizeof buf, "%04d: NE", i); break;
        case BC_LT:           snprintf(buf, sizeof buf, "%04d: LT", i); break;
        case BC_GT:           snprintf(buf, sizeof buf, "%04d: GT", i); break;
        case BC_LE:           snprintf(buf, sizeof buf, "%04d: LE", i); break;
        case BC_GE:           snprintf(buf, sizeof buf, "%04d: GE", i); break;
        case BC_JMP:          snprintf(buf, sizeof buf, "%04d: JMP -> %04d", i, in->a); break;
        case BC_JMP_IF_FALSE: snprintf(buf, sizeof buf, "%04d: JMP_IF_FALSE -> %04d", i, in->a); break;
        case BC_JMP_IF_TRUE:  snprintf(buf, sizeof buf, "%04d: JMP_IF_TRUE -> %04d", i, in->a); break;
        case BC_CALL:
            snprintf(buf, sizeof buf, "%04d: CALL %s (%d args)", i, p->fns[in->a].name, in->b);
            break;
        case BC_CALL_BUILTIN:
            snprintf(buf, sizeof buf, "%04d: CALL_BI %s (%d args)", i, builtin_name((BuiltinId)in->a), in->b);
            break;
        case BC_RET:          snprintf(buf, sizeof buf, "%04d: RET", i); break;
        case BC_MAKE_ARRAY:   snprintf(buf, sizeof buf, "%04d: MAKE_ARRAY (%d)", i, in->a); break;
        case BC_INDEX_GET:    snprintf(buf, sizeof buf, "%04d: INDEX_GET", i); break;
        case BC_INDEX_SET:    snprintf(buf, sizeof buf, "%04d: INDEX_SET", i); break;
        case BC_MAKE_STRUCT:
            snprintf(buf, sizeof buf, "%04d: MAKE_STRUCT %s (%d)", i, p->structs[in->a].name, in->b);
            break;
        case BC_FIELD_GET:    snprintf(buf, sizeof buf, "%04d: FIELD_GET #%d", i, in->a); break;
        case BC_FIELD_SET:    snprintf(buf, sizeof buf, "%04d: FIELD_SET #%d", i, in->a); break;
        case BC_HALT:         snprintf(buf, sizeof buf, "%04d: HALT", i); break;
        }
        sl_push(&p->disasm, buf);
    }
}

void bytecode_compile(Node *root, BytecodeProgram *out)
{
    Compiler c;
    int i, j;

    memset(out, 0, sizeof(*out));
    sl_init(&out->disasm);
    memset(&c, 0, sizeof(c));
    c.prog = out;
    enter_cg_scope(&c);

    /* Register structs & function entries first */
    for (i = 0; i < root->item_count; i++) {
        Node *n = root->items[i];
        if (n->kind == NODE_STRUCT_DECL) {
            StructInfo *si;
            if (out->struct_count == out->struct_cap) {
                out->struct_cap = out->struct_cap ? out->struct_cap * 2 : 8;
                out->structs = (StructInfo *)realloc(out->structs,
                                                     sizeof(StructInfo) * out->struct_cap);
            }
            si = &out->structs[out->struct_count++];
            si->name = xstrdup(n->name);
            si->field_count = n->param_count;
            si->field_names = (char **)calloc((size_t)(n->param_count ? n->param_count : 1), sizeof(char *));
            for (j = 0; j < n->param_count; j++)
                si->field_names[j] = xstrdup(n->params[j].name);
        } else if (n->kind == NODE_FN_DECL) {
            FnInfo *fi;
            if (out->fn_count == out->fn_cap) {
                out->fn_cap = out->fn_cap ? out->fn_cap * 2 : 16;
                out->fns = (FnInfo *)realloc(out->fns, sizeof(FnInfo) * out->fn_cap);
            }
            fi = &out->fns[out->fn_count++];
            fi->name = xstrdup(n->name);
            fi->arity = n->param_count;
            fi->entry_ip = 0;
            fi->local_count = 0;
        }
    }

    /* Jump over functions to main entry if there are any functions */
    {
        int j_main = -1;
        int fn_idx = 0;
        if (out->fn_count > 0)
            j_main = emit_jump(&c, BC_JMP, 1);

        for (i = 0; i < root->item_count; i++) {
            Node *fn = root->items[i];
            if (fn->kind == NODE_FN_DECL) {
                out->fns[fn_idx].entry_ip = out->code_count;
                c.in_fn = true;
                c.local_count = 0;
                enter_cg_scope(&c);
                for (j = 0; j < fn->param_count; j++)
                    alloc_var(&c, fn->params[j].name, NULL);
                gen_block(&c, fn->body);
                /* Implicit void return */
                emit(&c, BC_CONST, add_const_bool(&c, false), 0, fn->line);
                emit(&c, BC_RET, 0, 0, fn->line);
                exit_cg_scope(&c);
                out->fns[fn_idx].local_count = c.local_count;
                c.in_fn = false;
                fn_idx++;
            }
        }

        out->main_ip = out->code_count;
        if (j_main >= 0)
            patch_jump(&c, j_main, out->main_ip);

        for (i = 0; i < root->item_count; i++) {
            if (root->items[i]->kind != NODE_FN_DECL &&
                root->items[i]->kind != NODE_STRUCT_DECL) {
                gen_stmt(&c, root->items[i]);
            }
        }
        emit(&c, BC_HALT, 0, 0, root->line);
    }

    exit_cg_scope(&c);
    build_disasm(out);
}

void bytecode_free(BytecodeProgram *p)
{
    int i, j;
    free(p->code);
    for (i = 0; i < p->const_count; i++)
        free(p->consts[i].str_val);
    free(p->consts);
    for (i = 0; i < p->fn_count; i++)
        free(p->fns[i].name);
    free(p->fns);
    for (i = 0; i < p->struct_count; i++) {
        free(p->structs[i].name);
        for (j = 0; j < p->structs[i].field_count; j++)
            free(p->structs[i].field_names[j]);
        free(p->structs[i].field_names);
    }
    free(p->structs);
    sl_free(&p->disasm);
    memset(p, 0, sizeof(*p));
}
