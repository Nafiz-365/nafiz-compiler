/*
 * semantic.c - Two-pass semantic analyzer & type inferrer for Nafiz-365.
 *
 * Pass 1 (top-level): register struct definitions and function signatures
 *                     so mutual/forward references and recursion work.
 * Pass 2 (full AST):  check scopes, infer `let` types, type-check expressions,
 *                     arrays, structs, calls, returns, and break/continue.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "semantic/semantic.h"
#include "symbol_table/symbol_table.h"
#include "common.h"

static SymTab symtab;
static int loop_depth = 0;
static Type *current_fn_ret = NULL;

/* Recorded symbol table for --json output */
static SemSymbol *sym_list = NULL;
static int sym_count = 0;
static int sym_cap = 0;

static void record_symbol(const char *name, const char *type_str, int scope, int line)
{
    if (sym_count == sym_cap) {
        sym_cap = sym_cap ? sym_cap * 2 : 32;
        sym_list = (SemSymbol *)realloc(sym_list, sizeof(SemSymbol) * sym_cap);
        if (!sym_list) {
            fprintf(stderr, "fatal: out of memory\n");
            exit(1);
        }
    }
    sym_list[sym_count].name = xstrdup(name);
    sym_list[sym_count].type = xstrdup(type_str);
    sym_list[sym_count].scope = scope;
    sym_list[sym_count].line = line;
    sym_count++;
}

int sem_symbol_count(void) { return sym_count; }

const SemSymbol *sem_symbol_at(int idx)
{
    return (idx >= 0 && idx < sym_count) ? &sym_list[idx] : NULL;
}

void sem_symbols_clear(void)
{
    int i;
    for (i = 0; i < sym_count; i++) {
        free(sym_list[i].name);
        free(sym_list[i].type);
    }
    free(sym_list);
    sym_list = NULL;
    sym_count = sym_cap = 0;
}

static void sem_error(int line, const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    error_report(PHASE_SEMANTIC, line, "%s", buf);
}

static bool validate_type_exists(Type *t, int line)
{
    if (!t || t->kind == TY_ERROR)
        return false;
    if (t->kind == TY_ARRAY)
        return validate_type_exists(t->elem, line);
    if (t->kind == TY_STRUCT) {
        Symbol *s = symtab_lookup(&symtab, t->struct_name);
        if (!s || s->kind != SYM_STRUCT) {
            sem_error(line, "unknown struct type '%s'", t->struct_name);
            return false;
        }
    }
    return true;
}

static Symbol *resolve_or_report(int line, const char *name)
{
    Symbol *sym = symtab_lookup(&symtab, name);
    if (sym)
        return sym;
    sym = symtab_lookup_all(&symtab, name);
    if (sym) {
        sem_error(line,
                  "scope violation: variable '%s' declared at line %d in "
                  "scope %d is not visible in scope %d (out of scope)",
                  name, sym->line_declared, sym->scope,
                  symtab_current_scope(&symtab));
    } else {
        sem_error(line, "undeclared identifier '%s'", name);
    }
    return NULL;
}

static Type *check_expr(Node *n);
static void  check_stmt(Node *n);

static bool is_builtin_name(const char *name)
{
    return strcmp(name, "print") == 0 ||
           strcmp(name, "len") == 0 ||
           strcmp(name, "push") == 0 ||
           strcmp(name, "pop") == 0 ||
           strcmp(name, "str") == 0 ||
           strcmp(name, "int") == 0 ||
           strcmp(name, "float") == 0;
}

static Type *check_builtin_call(Node *n)
{
    int i;
    Type **arg_t = NULL;
    Type *ret = type_prim(TY_ERROR);

    if (n->item_count > 0) {
        arg_t = (Type **)calloc((size_t)n->item_count, sizeof(Type *));
        for (i = 0; i < n->item_count; i++)
            arg_t[i] = check_expr(n->items[i]);
    }

    if (strcmp(n->name, "print") == 0) {
        if (n->item_count < 1) {
            sem_error(n->line, "'print' expects at least 1 argument");
        } else {
            for (i = 0; i < n->item_count; i++) {
                if (arg_t[i]->kind == TY_VOID)
                    sem_error(n->line, "cannot print a void expression");
            }
        }
        ret = type_prim(TY_VOID);
    } else if (strcmp(n->name, "len") == 0) {
        if (n->item_count != 1) {
            sem_error(n->line, "'len' expects 1 argument, got %d", n->item_count);
        } else if (arg_t[0]->kind != TY_ERROR &&
                   arg_t[0]->kind != TY_ARRAY &&
                   arg_t[0]->kind != TY_STR) {
            sem_error(n->line, "'len' requires array or str, got %s",
                      type_to_string(arg_t[0]));
        } else {
            ret = type_prim(TY_INT);
        }
    } else if (strcmp(n->name, "push") == 0) {
        if (n->item_count != 2) {
            sem_error(n->line, "'push' expects 2 arguments (array, value), got %d",
                      n->item_count);
        } else if (arg_t[0]->kind != TY_ERROR) {
            if (arg_t[0]->kind != TY_ARRAY) {
                sem_error(n->line, "'push' first argument must be an array, got %s",
                          type_to_string(arg_t[0]));
            } else if (arg_t[1]->kind != TY_ERROR &&
                       !type_equals(arg_t[0]->elem, arg_t[1])) {
                sem_error(n->line,
                          "'push' element type mismatch: array has %s, got %s",
                          type_to_string(arg_t[0]->elem),
                          type_to_string(arg_t[1]));
            }
        }
        ret = type_prim(TY_VOID);
    } else if (strcmp(n->name, "pop") == 0) {
        if (n->item_count != 1) {
            sem_error(n->line, "'pop' expects 1 argument, got %d", n->item_count);
        } else if (arg_t[0]->kind != TY_ERROR) {
            if (arg_t[0]->kind != TY_ARRAY) {
                sem_error(n->line, "'pop' argument must be an array, got %s",
                          type_to_string(arg_t[0]));
            } else {
                ret = arg_t[0]->elem;
            }
        }
    } else if (strcmp(n->name, "str") == 0) {
        if (n->item_count != 1) {
            sem_error(n->line, "'str' expects 1 argument, got %d", n->item_count);
        } else if (arg_t[0]->kind == TY_VOID) {
            sem_error(n->line, "cannot convert void to str");
        } else {
            ret = type_prim(TY_STR);
        }
    } else if (strcmp(n->name, "int") == 0) {
        if (n->item_count != 1) {
            sem_error(n->line, "'int' expects 1 argument, got %d", n->item_count);
        } else if (arg_t[0]->kind != TY_ERROR &&
                   arg_t[0]->kind != TY_INT &&
                   arg_t[0]->kind != TY_FLOAT &&
                   arg_t[0]->kind != TY_BOOL &&
                   arg_t[0]->kind != TY_STR) {
            sem_error(n->line, "cannot convert %s to int",
                      type_to_string(arg_t[0]));
        } else {
            ret = type_prim(TY_INT);
        }
    } else if (strcmp(n->name, "float") == 0) {
        if (n->item_count != 1) {
            sem_error(n->line, "'float' expects 1 argument, got %d", n->item_count);
        } else if (arg_t[0]->kind != TY_ERROR &&
                   arg_t[0]->kind != TY_INT &&
                   arg_t[0]->kind != TY_FLOAT &&
                   arg_t[0]->kind != TY_STR) {
            sem_error(n->line, "cannot convert %s to float",
                      type_to_string(arg_t[0]));
        } else {
            ret = type_prim(TY_FLOAT);
        }
    }

    free(arg_t);
    return ret;
}

static Type *check_expr(Node *n)
{
    Type *res = type_prim(TY_ERROR);
    if (!n)
        return res;

    switch (n->kind) {
    case NODE_INT_LIT:   res = type_prim(TY_INT);   break;
    case NODE_FLOAT_LIT: res = type_prim(TY_FLOAT); break;
    case NODE_BOOL_LIT:  res = type_prim(TY_BOOL);  break;
    case NODE_STR_LIT:   res = type_prim(TY_STR);   break;

    case NODE_VAR_REF: {
        Symbol *sym = resolve_or_report(n->line, n->name);
        if (sym) {
            if (sym->kind != SYM_VAR) {
                sem_error(n->line, "'%s' is not a variable", n->name);
            } else {
                res = sym->type;
            }
        }
        break;
    }

    case NODE_ARRAY_LIT: {
        Type *elem_t = NULL;
        int i;
        bool ok = true;
        if (n->item_count == 0) {
            /* Type will be checked/adopted by VarDecl if annotated */
            res = type_array(type_prim(TY_VOID));
        } else {
            elem_t = check_expr(n->items[0]);
            if (elem_t->kind == TY_ERROR)
                ok = false;
            for (i = 1; i < n->item_count; i++) {
                Type *t = check_expr(n->items[i]);
                if (t->kind == TY_ERROR) {
                    ok = false;
                } else if (ok && !type_equals(elem_t, t)) {
                    sem_error(n->line,
                              "array literal elements must have uniform type (expected %s, got %s)",
                              type_to_string(elem_t), type_to_string(t));
                    ok = false;
                }
            }
            res = ok ? type_array(elem_t) : type_prim(TY_ERROR);
        }
        break;
    }

    case NODE_UNOP: {
        Type *t = check_expr(n->left);
        if (t->kind == TY_ERROR)
            break;
        if (n->op == OP_NOT) {
            if (t->kind != TY_BOOL)
                sem_error(n->line, "invalid operand for 'not'/'!' (expected bool, got %s)",
                          type_to_string(t));
            else
                res = type_prim(TY_BOOL);
        } else {
            if (!type_is_numeric(t))
                sem_error(n->line, "invalid operand for unary '-' (expected numeric, got %s)",
                          type_to_string(t));
            else
                res = t;
        }
        break;
    }

    case NODE_BINOP: {
        Type *lt = check_expr(n->left);
        Type *rt = check_expr(n->right);
        if (lt->kind == TY_ERROR || rt->kind == TY_ERROR)
            break;

        switch (n->op) {
        case OP_ADD:
            if (lt->kind == TY_STR && rt->kind == TY_STR) {
                res = type_prim(TY_STR);
            } else if (type_is_numeric(lt) && type_is_numeric(rt)) {
                res = (lt->kind == TY_FLOAT || rt->kind == TY_FLOAT)
                          ? type_prim(TY_FLOAT)
                          : type_prim(TY_INT);
            } else {
                sem_error(n->line,
                          "invalid operands for '+' (got %s and %s)",
                          type_to_string(lt), type_to_string(rt));
            }
            break;

        case OP_SUB:
        case OP_MUL:
        case OP_DIV:
            if (!type_is_numeric(lt) || !type_is_numeric(rt)) {
                sem_error(n->line,
                          "invalid operands for '%s' (expected numeric, got %s and %s)",
                          op_to_string(n->op), type_to_string(lt), type_to_string(rt));
            } else {
                res = (lt->kind == TY_FLOAT || rt->kind == TY_FLOAT)
                          ? type_prim(TY_FLOAT)
                          : type_prim(TY_INT);
            }
            break;

        case OP_MOD:
            if (lt->kind != TY_INT || rt->kind != TY_INT) {
                sem_error(n->line,
                          "invalid operands for '%%' (expected int and int, got %s and %s)",
                          type_to_string(lt), type_to_string(rt));
            } else {
                res = type_prim(TY_INT);
            }
            break;

        case OP_LT:
        case OP_GT:
        case OP_LE:
        case OP_GE:
            if (!type_is_numeric(lt) || !type_is_numeric(rt)) {
                sem_error(n->line,
                          "invalid operands for '%s' (expected numeric, got %s and %s)",
                          op_to_string(n->op), type_to_string(lt), type_to_string(rt));
            } else {
                res = type_prim(TY_BOOL);
            }
            break;

        case OP_EQ:
        case OP_NE:
            if (!type_equals(lt, rt)) {
                sem_error(n->line,
                          "invalid operands for '%s' (cannot compare %s and %s)",
                          op_to_string(n->op), type_to_string(lt), type_to_string(rt));
            } else {
                res = type_prim(TY_BOOL);
            }
            break;

        case OP_AND:
        case OP_OR:
            if (lt->kind != TY_BOOL || rt->kind != TY_BOOL) {
                sem_error(n->line,
                          "invalid operands for '%s' (expected bool, got %s and %s)",
                          op_to_string(n->op), type_to_string(lt), type_to_string(rt));
            } else {
                res = type_prim(TY_BOOL);
            }
            break;

        default:
            break;
        }
        break;
    }

    case NODE_CALL: {
        if (is_builtin_name(n->name)) {
            res = check_builtin_call(n);
            break;
        }
        Symbol *sym = resolve_or_report(n->line, n->name);
        int i;
        if (!sym) {
            for (i = 0; i < n->item_count; i++)
                check_expr(n->items[i]);
            break;
        }
        if (sym->kind != SYM_FN && sym->kind != SYM_STRUCT) {
            sem_error(n->line, "'%s' is not callable", n->name);
            break;
        }
        if (n->item_count != sym->param_count) {
            sem_error(n->line, "%s '%s' expects %d argument(s), got %d",
                      sym->kind == SYM_STRUCT ? "struct constructor" : "function",
                      n->name, sym->param_count, n->item_count);
            for (i = 0; i < n->item_count; i++)
                check_expr(n->items[i]);
            break;
        }
        for (i = 0; i < n->item_count; i++) {
            Type *at = check_expr(n->items[i]);
            if (at->kind != TY_ERROR && !type_equals(at, sym->params[i].type)) {
                sem_error(n->line,
                          "argument %d of '%s': expected %s, got %s",
                          i + 1, n->name,
                          type_to_string(sym->params[i].type),
                          type_to_string(at));
            }
        }
        res = sym->type;
        break;
    }

    case NODE_INDEX: {
        Type *tt = check_expr(n->left);
        Type *it = check_expr(n->right);
        if (it->kind != TY_ERROR && it->kind != TY_INT) {
            sem_error(n->line, "index must be int, got %s", type_to_string(it));
        }
        if (tt->kind == TY_ARRAY) {
            res = tt->elem;
        } else if (tt->kind == TY_STR) {
            res = type_prim(TY_STR);
        } else if (tt->kind != TY_ERROR) {
            sem_error(n->line, "cannot index value of type %s", type_to_string(tt));
        }
        break;
    }

    case NODE_FIELD: {
        Type *tt = check_expr(n->left);
        if (tt->kind == TY_ERROR)
            break;
        if (tt->kind != TY_STRUCT) {
            sem_error(n->line, "cannot access field '.%s' on non-struct type %s",
                      n->name, type_to_string(tt));
            break;
        }
        Symbol *st = symtab_lookup(&symtab, tt->struct_name);
        if (st && st->kind == SYM_STRUCT) {
            int i;
            bool found = false;
            for (i = 0; i < st->param_count; i++) {
                if (strcmp(st->params[i].name, n->name) == 0) {
                    res = st->params[i].type;
                    found = true;
                    break;
                }
            }
            if (!found) {
                sem_error(n->line, "struct '%s' has no field '%s'",
                          tt->struct_name, n->name);
            }
        }
        break;
    }

    case NODE_RANGE: {
        Type *lt = check_expr(n->left);
        Type *rt = check_expr(n->right);
        if (lt->kind != TY_ERROR && lt->kind != TY_INT)
            sem_error(n->line, "range start must be int, got %s", type_to_string(lt));
        if (rt->kind != TY_ERROR && rt->kind != TY_INT)
            sem_error(n->line, "range end must be int, got %s", type_to_string(rt));
        res = type_array(type_prim(TY_INT));
        break;
    }

    default:
        break;
    }

    n->inferred_type = res;
    return res;
}

static bool stmt_guarantees_return(Node *n)
{
    int i;
    if (!n)
        return false;
    switch (n->kind) {
    case NODE_RETURN:
        return true;
    case NODE_BLOCK:
        for (i = 0; i < n->item_count; i++) {
            if (stmt_guarantees_return(n->items[i]))
                return true;
        }
        return false;
    case NODE_IF:
        return n->else_b &&
               stmt_guarantees_return(n->then_b) &&
               stmt_guarantees_return(n->else_b);
    default:
        return false;
    }
}

static void check_block_items(Node *blk)
{
    int i;
    if (!blk)
        return;
    for (i = 0; i < blk->item_count; i++)
        check_stmt(blk->items[i]);
}

static void check_stmt(Node *n)
{
    int i;
    if (!n)
        return;

    switch (n->kind) {
    case NODE_VAR_DECL: {
        int redeclared = 0;
        Type *init_t = check_expr(n->init);
        Type *final_t = n->decl_type;

        if (symtab_lookup_current(&symtab, n->name) != NULL) {
            Symbol *old = symtab_lookup_current(&symtab, n->name);
            sem_error(n->line,
                      "redeclaration of '%s' (first declared at line %d in scope %d)",
                      n->name, old->line_declared, old->scope);
            redeclared = 1;
        }

        if (final_t) {
            validate_type_exists(final_t, n->line);
            /* Allow `let xs: int[] = []` */
            if (n->init && n->init->kind == NODE_ARRAY_LIT &&
                n->init->item_count == 0 && final_t->kind == TY_ARRAY) {
                n->init->inferred_type = final_t;
                init_t = final_t;
            }
            if (init_t->kind != TY_ERROR && !type_equals(final_t, init_t)) {
                sem_error(n->line,
                          "type mismatch: '%s' is declared %s but initializer has type %s",
                          n->name, type_to_string(final_t), type_to_string(init_t));
            }
        } else {
            if (n->init && n->init->kind == NODE_ARRAY_LIT &&
                n->init->item_count == 0) {
                sem_error(n->line,
                          "cannot infer element type of empty array '[]' for '%s'; add a type annotation",
                          n->name);
                final_t = type_prim(TY_ERROR);
            } else if (init_t->kind == TY_VOID) {
                sem_error(n->line, "cannot assign void expression to '%s'", n->name);
                final_t = type_prim(TY_ERROR);
            } else {
                final_t = init_t;
            }
        }

        n->inferred_type = final_t;
        if (!redeclared && final_t->kind != TY_ERROR) {
            if (symtab_insert(&symtab, n->name, SYM_VAR, final_t,
                              NULL, 0, n->line, NULL) == SYM_OK) {
                record_symbol(n->name, type_to_string(final_t),
                              symtab_current_scope(&symtab), n->line);
            }
        }
        break;
    }

    case NODE_ASSIGN: {
        Type *lhs_t = check_expr(n->target);
        Type *rhs_t = check_expr(n->value);
        if (n->target->kind == NODE_INDEX &&
            n->target->left->inferred_type &&
            n->target->left->inferred_type->kind == TY_STR) {
            sem_error(n->line, "strings are immutable and cannot be assigned by index");
        } else if (lhs_t->kind != TY_ERROR && rhs_t->kind != TY_ERROR &&
                   !type_equals(lhs_t, rhs_t)) {
            sem_error(n->line, "type mismatch in assignment: cannot assign %s to %s",
                      type_to_string(rhs_t), type_to_string(lhs_t));
        }
        break;
    }

    case NODE_EXPR_STMT:
        check_expr(n->value);
        break;

    case NODE_IF: {
        Type *ct = check_expr(n->cond);
        if (ct->kind != TY_ERROR && ct->kind != TY_BOOL) {
            sem_error(n->line, "condition of 'if'/'elif' must be bool, got %s",
                      type_to_string(ct));
        }
        symtab_enter_scope(&symtab);
        check_block_items(n->then_b);
        symtab_exit_scope(&symtab);
        if (n->else_b) {
            if (n->else_b->kind == NODE_IF) {
                check_stmt(n->else_b);
            } else {
                symtab_enter_scope(&symtab);
                check_block_items(n->else_b);
                symtab_exit_scope(&symtab);
            }
        }
        break;
    }

    case NODE_WHILE: {
        Type *ct = check_expr(n->cond);
        if (ct->kind != TY_ERROR && ct->kind != TY_BOOL) {
            sem_error(n->line, "condition of 'while' must be bool, got %s",
                      type_to_string(ct));
        }
        loop_depth++;
        symtab_enter_scope(&symtab);
        check_block_items(n->body);
        symtab_exit_scope(&symtab);
        loop_depth--;
        break;
    }

    case NODE_FOR: {
        Type *it = check_expr(n->iter);
        Type *var_t = type_prim(TY_ERROR);
        if (n->iter && n->iter->kind == NODE_RANGE) {
            var_t = type_prim(TY_INT);
        } else if (it->kind == TY_ARRAY) {
            var_t = it->elem;
        } else if (it->kind == TY_STR) {
            var_t = type_prim(TY_STR);
        } else if (it->kind != TY_ERROR) {
            sem_error(n->line, "'for' loop requires range, array, or str, got %s",
                      type_to_string(it));
        }

        loop_depth++;
        symtab_enter_scope(&symtab);
        if (var_t->kind != TY_ERROR) {
            symtab_insert(&symtab, n->name, SYM_VAR, var_t,
                          NULL, 0, n->line, NULL);
            record_symbol(n->name, type_to_string(var_t),
                          symtab_current_scope(&symtab), n->line);
        }
        check_block_items(n->body);
        symtab_exit_scope(&symtab);
        loop_depth--;
        break;
    }

    case NODE_BREAK:
        if (loop_depth <= 0)
            sem_error(n->line, "'break' used outside of a loop");
        break;

    case NODE_CONTINUE:
        if (loop_depth <= 0)
            sem_error(n->line, "'continue' used outside of a loop");
        break;

    case NODE_RETURN: {
        if (!current_fn_ret) {
            sem_error(n->line, "'return' used outside of a function");
            if (n->value) check_expr(n->value);
            break;
        }
        if (n->value) {
            Type *vt = check_expr(n->value);
            if (current_fn_ret->kind == TY_VOID) {
                sem_error(n->line, "void function cannot return a value");
            } else if (vt->kind != TY_ERROR && !type_equals(vt, current_fn_ret)) {
                sem_error(n->line, "return type mismatch: expected %s, got %s",
                          type_to_string(current_fn_ret), type_to_string(vt));
            }
        } else if (current_fn_ret->kind != TY_VOID) {
            sem_error(n->line, "non-void function must return a value of type %s",
                      type_to_string(current_fn_ret));
        }
        break;
    }

    case NODE_FN_DECL: {
        int saved_loop = loop_depth;
        Type *saved_ret = current_fn_ret;
        if (symtab_current_scope(&symtab) != 0) {
            sem_error(n->line, "functions must be declared at top level");
            break;
        }
        loop_depth = 0;
        current_fn_ret = n->ret_type;
        symtab_enter_scope(&symtab);
        for (i = 0; i < n->param_count; i++) {
            validate_type_exists(n->params[i].type, n->line);
            if (symtab_insert(&symtab, n->params[i].name, SYM_VAR,
                              n->params[i].type, NULL, 0, n->line, NULL) == SYM_REDECL) {
                sem_error(n->line, "duplicate parameter name '%s' in function '%s'",
                          n->params[i].name, n->name);
            } else {
                record_symbol(n->params[i].name,
                              type_to_string(n->params[i].type),
                              symtab_current_scope(&symtab), n->line);
            }
        }
        check_block_items(n->body);
        if (n->ret_type->kind != TY_VOID && !stmt_guarantees_return(n->body)) {
            sem_error(n->line, "function '%s' must return a value of type %s on all paths",
                      n->name, type_to_string(n->ret_type));
        }
        symtab_exit_scope(&symtab);
        loop_depth = saved_loop;
        current_fn_ret = saved_ret;
        break;
    }

    case NODE_STRUCT_DECL:
        /* Registered and validated in Pass 1 */
        break;

    case NODE_BLOCK:
        symtab_enter_scope(&symtab);
        check_block_items(n);
        symtab_exit_scope(&symtab);
        break;

    default:
        break;
    }
}

static void register_top_level(Node *prog)
{
    int i, j;
    /* 1a. Register struct names */
    for (i = 0; i < prog->item_count; i++) {
        Node *st = prog->items[i];
        if (st->kind == NODE_STRUCT_DECL) {
            if (is_builtin_name(st->name)) {
                sem_error(st->line, "cannot shadow built-in '%s'", st->name);
            } else if (symtab_insert(&symtab, st->name, SYM_STRUCT,
                                     type_struct(st->name), st->params,
                                     st->param_count, st->line, NULL) == SYM_REDECL) {
                sem_error(st->line, "redeclaration of struct '%s'", st->name);
            } else {
                record_symbol(st->name, "struct", 0, st->line);
            }
        }
    }
    /* 1b. Validate struct field names & types */
    for (i = 0; i < prog->item_count; i++) {
        Node *st = prog->items[i];
        if (st->kind == NODE_STRUCT_DECL) {
            for (j = 0; j < st->param_count; j++) {
                int k;
                validate_type_exists(st->params[j].type, st->line);
                for (k = 0; k < j; k++) {
                    if (strcmp(st->params[k].name, st->params[j].name) == 0) {
                        sem_error(st->line, "duplicate field '%s' in struct '%s'",
                                  st->params[j].name, st->name);
                        break;
                    }
                }
            }
        }
    }
    /* 1c. Register function signatures */
    for (i = 0; i < prog->item_count; i++) {
        Node *fn = prog->items[i];
        if (fn->kind == NODE_FN_DECL) {
            char sig[256];
            if (is_builtin_name(fn->name)) {
                sem_error(fn->line, "cannot redefine built-in '%s'", fn->name);
                continue;
            }
            validate_type_exists(fn->ret_type, fn->line);
            for (j = 0; j < fn->param_count; j++)
                validate_type_exists(fn->params[j].type, fn->line);
            if (symtab_insert(&symtab, fn->name, SYM_FN, fn->ret_type,
                              fn->params, fn->param_count, fn->line, NULL) == SYM_REDECL) {
                sem_error(fn->line, "redeclaration of function '%s'", fn->name);
            } else {
                snprintf(sig, sizeof sig, "fn -> %s", type_to_string(fn->ret_type));
                record_symbol(fn->name, sig, 0, fn->line);
            }
        }
    }
}

int semantic_analyze(Node *root)
{
    int i;
    sem_symbols_clear();
    symtab_init(&symtab);
    loop_depth = 0;
    current_fn_ret = NULL;

    if (root && root->kind == NODE_PROGRAM) {
        register_top_level(root);
        for (i = 0; i < root->item_count; i++)
            check_stmt(root->items[i]);
    }

    symtab_destroy(&symtab);
    return error_count(PHASE_SEMANTIC);
}
