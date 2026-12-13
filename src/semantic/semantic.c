/*
 * semantic.c - Simple type and nested-scope checker for the mini language.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "semantic/semantic.h"
#include "symbol_table/symbol_table.h"
#include "common.h"

static SymTab symtab;
static SemSymbol *sym_list;
static int sym_count;
static int sym_cap;

static void record_symbol(const char *name, const char *type, int scope, int line)
{
    if (sym_count == sym_cap) {
        sym_cap = sym_cap ? sym_cap * 2 : 32;
        sym_list = (SemSymbol *)realloc(sym_list, sizeof(SemSymbol) * sym_cap);
    }
    sym_list[sym_count].name = xstrdup(name);
    sym_list[sym_count].type = xstrdup(type);
    sym_list[sym_count].scope = scope;
    sym_list[sym_count].line = line;
    sym_count++;
}

int sem_symbol_count(void) { return sym_count; }
const SemSymbol *sem_symbol_at(int i)
{
    return (i >= 0 && i < sym_count) ? &sym_list[i] : NULL;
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
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    error_report(PHASE_SEMANTIC, line, "%s", buf);
}

static Type *check_expr(Node *n);

static Symbol *resolve_variable(Node *n)
{
    Symbol *symbol = symtab_lookup(&symtab, n->name);
    if (!symbol) {
        Symbol *closed = symtab_lookup_all(&symtab, n->name);
        if (closed)
            sem_error(n->line,
                      "scope violation: variable '%s' was declared in scope %d "
                      "and is not visible in scope %d",
                      n->name, closed->scope, symtab_current_scope(&symtab));
        else
            sem_error(n->line, "undeclared variable '%s'", n->name);
        return NULL;
    }
    return symbol;
}

static bool assignable(const Type *destination, const Type *source)
{
    if (!destination || !source) return false;
    if (destination->kind == TY_ERROR || source->kind == TY_ERROR) return false;
    if (destination->kind == TY_FLOAT && source->kind == TY_INT) return true;
    return type_equals(destination, source);
}

static Type *check_expr(Node *n)
{
    if (!n) return type_prim(TY_ERROR);

    switch (n->kind) {
    case NODE_INT_LIT:
        n->inferred_type = type_prim(TY_INT);
        break;
    case NODE_FLOAT_LIT:
        n->inferred_type = type_prim(TY_FLOAT);
        break;
    case NODE_BOOL_LIT:
        n->inferred_type = type_prim(TY_BOOL);
        break;
    case NODE_VAR_REF: {
        Symbol *symbol = resolve_variable(n);
        n->inferred_type = symbol ? symbol->type : type_prim(TY_ERROR);
        break;
    }
    case NODE_BINOP: {
        Type *left = check_expr(n->left);
        Type *right = check_expr(n->right);
        if (n->op == OP_AND || n->op == OP_OR) {
            if (left->kind != TY_BOOL)
                sem_error(n->line, "logical operator requires bool operands");
            if (right->kind != TY_BOOL)
                sem_error(n->line, "logical operator requires bool operands");
            n->inferred_type = type_prim(TY_BOOL);
        } else if (n->op == OP_LT || n->op == OP_GT ||
                   n->op == OP_LE || n->op == OP_GE) {
            if (!type_is_numeric(left) || !type_is_numeric(right))
                sem_error(n->line, "relational operator requires numeric operands");
            n->inferred_type = type_prim(TY_BOOL);
        } else if (n->op == OP_EQ || n->op == OP_NE) {
            if (!type_equals(left, right))
                sem_error(n->line, "equality operator requires operands of the same type");
            n->inferred_type = type_prim(TY_BOOL);
        } else if (n->op == OP_MOD) {
            if (left->kind != TY_INT || right->kind != TY_INT)
                sem_error(n->line, "'%' requires int operands");
            n->inferred_type = type_prim(TY_INT);
        } else {
            if (!type_is_numeric(left) || !type_is_numeric(right))
                sem_error(n->line, "arithmetic operator requires numeric operands");
            n->inferred_type =
                (left->kind == TY_FLOAT || right->kind == TY_FLOAT)
                    ? type_prim(TY_FLOAT) : type_prim(TY_INT);
        }
        break;
    }
    case NODE_UNOP: {
        Type *operand = check_expr(n->left);
        if (n->op == OP_NOT) {
            if (operand->kind != TY_BOOL)
                sem_error(n->line, "'!' requires a bool operand");
            n->inferred_type = type_prim(TY_BOOL);
        } else {
            if (!type_is_numeric(operand))
                sem_error(n->line, "unary '-' requires a numeric operand");
            n->inferred_type = operand;
        }
        break;
    }
    case NODE_CALL: {
        int i;
        n->inferred_type = type_prim(TY_ERROR);
        if (strcmp(n->name, "print") == 0) {
            if (n->item_count == 0)
                sem_error(n->line, "'print' requires an expression");
            for (i = 0; i < n->item_count; i++) {
                Type *arg = check_expr(n->items[i]);
                if (arg->kind == TY_ERROR)
                    sem_error(n->line, "'print' received an invalid expression");
            }
            n->inferred_type = type_prim(TY_ERROR);
        } else {
            sem_error(n->line, "undeclared function '%s'", n->name);
        }
        break;
    }
    default:
        n->inferred_type = type_prim(TY_ERROR);
        break;
    }
    return n->inferred_type;
}

static void check_stmt(Node *n);

static void check_block(Node *block)
{
    int i;
    symtab_enter_scope(&symtab);
    for (i = 0; i < block->item_count; i++)
        check_stmt(block->items[i]);
    symtab_exit_scope(&symtab);
}

static void check_stmt(Node *n)
{
    if (!n) return;
    switch (n->kind) {
    case NODE_VAR_DECL: {
        Type *source = n->init ? check_expr(n->init) : n->decl_type;
        Symbol *symbol;
        InsertResult result = symtab_insert(&symtab, n->name, SYM_VAR,
                                            n->decl_type, n->line, &symbol);
        if (result == SYM_REDECL)
            sem_error(n->line, "redeclaration of '%s' in the same scope", n->name);
        if (n->init && !assignable(n->decl_type, source))
            sem_error(n->line, "type mismatch: cannot initialize %s with %s",
                      type_to_string(n->decl_type), type_to_string(source));
        record_symbol(n->name, type_to_string(n->decl_type),
                      symtab_current_scope(&symtab), n->line);
        break;
    }
    case NODE_ASSIGN: {
        Symbol *symbol = symtab_lookup(&symtab, n->target->name);
        if (!symbol) {
            resolve_variable(n->target);
        } else {
            Type *source = check_expr(n->value);
            if (!assignable(symbol->type, source))
                sem_error(n->line, "invalid assignment: cannot assign %s to %s",
                          type_to_string(source), type_to_string(symbol->type));
        }
        break;
    }
    case NODE_EXPR_STMT:
        check_expr(n->value);
        break;
    case NODE_IF:
        if (check_expr(n->cond)->kind != TY_BOOL)
            sem_error(n->line, "if condition must have bool type");
        check_block(n->then_b);
        if (n->else_b) check_block(n->else_b);
        break;
    case NODE_WHILE:
        if (check_expr(n->cond)->kind != TY_BOOL)
            sem_error(n->line, "while condition must have bool type");
        check_block(n->body);
        break;
    default:
        break;
    }
}

int semantic_analyze(Node *root)
{
    int i;
    symtab_destroy(&symtab);
    symtab_init(&symtab);
    sem_symbols_clear();
    if (!root) return 1;
    for (i = 0; i < root->item_count; i++)
        check_stmt(root->items[i]);
    return error_count(PHASE_SEMANTIC) == 0 ? 0 : 1;
}
