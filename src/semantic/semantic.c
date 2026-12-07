/*
 * semantic.c - semantic analyzer.
 *
 * One pass over the AST.  Two mutually recursive functions do all the work:
 *
 *   check_stmt(Node *)   - statements: declarations, assignments, control
 *                          flow, print, blocks.  Opens/closes scopes.
 *   check_expr(Node *)   - expressions: returns the *type* of the
 *                          expression (TYPE_ERROR when a message was
 *                          already printed for it).
 *
 * Design rules that keep the output clean:
 *  - TYPE_ERROR propagates silently: once a sub-expression is broken we do
 *    not print follow-up messages for its parents (no error cascades).
 *  - An initializer is checked *before* the new name becomes visible, so
 *    `int x = x;` is correctly reported as "undeclared variable 'x'".
 *  - if/while bodies always open a scope, whether or not the body is a
 *    braced block, so `if (c) int x;` also confines `x`.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "semantic.h"
#include "symbol_table/symbol_table.h"
#include "common/common.h"

static SymTab symtab;      /* the one table used during this analysis */

/* ------------------------------------------------------------------ */
/* Recorded symbol table (for --json)                                  */
/* ------------------------------------------------------------------ */

static SemSymbol *sym_list = NULL;
static int sym_count = 0;
static int sym_cap = 0;

/* Remember one successfully inserted declaration, in insertion order. */
static void record_symbol(const char *name, Type type, int scope, int line)
{
    if (sym_count == sym_cap) {
        sym_cap = sym_cap ? sym_cap * 2 : 32;
        sym_list = (SemSymbol *)realloc(sym_list,
                                        sizeof(SemSymbol) * sym_cap);
        if (!sym_list) {
            fprintf(stderr, "fatal: out of memory\n");
            exit(1);
        }
    }
    sym_list[sym_count].name = xstrdup(name);
    sym_list[sym_count].type = type;
    sym_list[sym_count].scope = scope;
    sym_list[sym_count].line = line;
    sym_count++;
}

int sem_symbol_count(void)
{
    return sym_count;
}

const SemSymbol *sem_symbol_at(int idx)
{
    return (idx >= 0 && idx < sym_count) ? &sym_list[idx] : NULL;
}

void sem_symbols_clear(void)
{
    int i;
    for (i = 0; i < sym_count; i++)
        free(sym_list[i].name);
    free(sym_list);
    sym_list = NULL;
    sym_count = sym_cap = 0;
}

/* ------------------------------------------------------------------ */
/* Error reporting                                                     */
/* ------------------------------------------------------------------ */

/* Print/record "Semantic error at line N: <formatted message>". */
static void sem_error(int line, const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    error_report(PHASE_SEMANTIC, line, "%s", buf);
}

static int is_numeric(Type t)
{
    return t == TYPE_INT || t == TYPE_FLOAT;
}

/* ------------------------------------------------------------------ */
/* Expression checking                                                 */
/* ------------------------------------------------------------------ */

/* Report an undeclared use, distinguishing "never declared" from
 * "declared but out of scope" (the spec lists these as two errors).
 * Returns the symbol, or NULL when the name cannot be resolved. */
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
        sem_error(line, "undeclared variable '%s'", name);
    }
    return NULL;
}

/* Type-check an expression node and return its type. */
static Type check_expr(Node *n)
{
    Type lt, rt;

    if (!n)
        return TYPE_ERROR;

    switch (n->kind) {

    case NODE_INT_LIT:
        return TYPE_INT;

    case NODE_FLOAT_LIT:
        return TYPE_FLOAT;

    case NODE_BOOL_LIT:
        return TYPE_BOOL;

    case NODE_VAR_REF: {
        Symbol *sym = resolve_or_report(n->line, n->name);
        return sym ? sym->type : TYPE_ERROR;
    }

    case NODE_UNOP: {
        Type t = check_expr(n->left);
        if (t == TYPE_ERROR)
            return TYPE_ERROR;
        if (n->op == OP_NOT) {                    /* !  */
            if (t != TYPE_BOOL) {
                sem_error(n->line,
                          "invalid operand type for '!' (logical not "
                          "requires bool, got %s)", type_to_string(t));
                return TYPE_ERROR;
            }
            return TYPE_BOOL;
        }
        /* unary minus */
        if (!is_numeric(t)) {
            sem_error(n->line,
                      "invalid operand type for unary '-' (requires a "
                      "numeric operand, got %s)", type_to_string(t));
            return TYPE_ERROR;
        }
        return t;
    }

    case NODE_BINOP:
        lt = check_expr(n->left);
        rt = check_expr(n->right);
        if (lt == TYPE_ERROR || rt == TYPE_ERROR)
            return TYPE_ERROR;          /* already reported below */

        switch (n->op) {

        /* ---- arithmetic: int/float only, mixed gives float ---- */
        case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:
            if (!is_numeric(lt) || !is_numeric(rt)) {
                sem_error(n->line,
                          "invalid operand types for '%s' (arithmetic "
                          "requires numeric operands, got %s and %s)",
                          op_to_string(n->op),
                          type_to_string(lt), type_to_string(rt));
                return TYPE_ERROR;
            }
            return (lt == TYPE_FLOAT || rt == TYPE_FLOAT)
                   ? TYPE_FLOAT : TYPE_INT;

        /* ---- modulus: int only (spec: `%` on floats is an error) ---- */
        case OP_MOD:
            if (lt != TYPE_INT || rt != TYPE_INT) {
                sem_error(n->line,
                          "invalid operand types for '%%' (modulus "
                          "requires int operands, got %s and %s)",
                          type_to_string(lt), type_to_string(rt));
                return TYPE_ERROR;
            }
            return TYPE_INT;

        /* ---- relational: numeric operands, result bool ---- */
        case OP_LT: case OP_GT: case OP_LE: case OP_GE:
            if (!is_numeric(lt) || !is_numeric(rt)) {
                sem_error(n->line,
                          "invalid operand types for '%s' (relational "
                          "operator requires numeric operands, got %s "
                          "and %s)", op_to_string(n->op),
                          type_to_string(lt), type_to_string(rt));
                return TYPE_ERROR;
            }
            return TYPE_BOOL;

        /* ---- equality: both sides must have the *same* type ---- */
        case OP_EQ: case OP_NE:
            if (lt != rt) {
                sem_error(n->line,
                          "invalid operand types for '%s' (operands must "
                          "have the same type, got %s and %s)",
                          op_to_string(n->op),
                          type_to_string(lt), type_to_string(rt));
                return TYPE_ERROR;
            }
            return TYPE_BOOL;

        /* ---- logical: bool operands only ---- */
        case OP_AND: case OP_OR:
            if (lt != TYPE_BOOL || rt != TYPE_BOOL) {
                sem_error(n->line,
                          "invalid operand types for '%s' (logical "
                          "operator requires bool operands, got %s and "
                          "%s)", op_to_string(n->op),
                          type_to_string(lt), type_to_string(rt));
                return TYPE_ERROR;
            }
            return TYPE_BOOL;

        default:
            return TYPE_ERROR;
        }

    default:
        /* Expressions never contain statements. */
        return TYPE_ERROR;
    }
}

/* ------------------------------------------------------------------ */
/* Statement checking                                                  */
/* ------------------------------------------------------------------ */

static void check_stmt(Node *n)
{
    int i;

    if (!n)
        return;

    switch (n->kind) {

    case NODE_VAR_DECL: {
        int redeclared = 0;
        Type init_t = TYPE_ERROR;

        /* 1. redeclaration check (same scope only) */
        Symbol *old = symtab_lookup_current(&symtab, n->name);
        if (old) {
            sem_error(n->line,
                      "redeclaration of '%s' (first declared at line %d "
                      "in scope %d)", n->name, old->line_declared,
                      old->scope);
            redeclared = 1;
        }

        /* 2. type-check the initializer in the *enclosing* scope */
        if (n->init) {
            init_t = check_expr(n->init);
            if (init_t != TYPE_ERROR && init_t != n->type) {
                sem_error(n->line,
                          "type mismatch: variable '%s' is declared %s "
                          "but its initializer has type %s",
                          n->name, type_to_string(n->type),
                          type_to_string(init_t));
            }
        }

        /* 3. make the name visible (keep the first one on redeclaration) */
        if (!redeclared && symtab_insert(&symtab, n->name, n->type,
                                         n->line) == SYM_OK) {
            /* remember it for the --json symbol table */
            record_symbol(n->name, n->type,
                          symtab_current_scope(&symtab), n->line);
        }
        break;
    }

    case NODE_ASSIGN: {
        Symbol *sym = resolve_or_report(n->line, n->name);
        Type val_t = check_expr(n->value);
        if (sym && val_t != TYPE_ERROR && val_t != sym->type) {
            sem_error(n->line,
                      "type mismatch: cannot assign a value of type %s "
                      "to variable '%s' of type %s",
                      type_to_string(val_t), n->name,
                      type_to_string(sym->type));
        }
        break;
    }

    case NODE_IF: {
        Type c = check_expr(n->cond);
        if (c != TYPE_ERROR && c != TYPE_BOOL)
            sem_error(n->line, "condition of 'if' must be bool, got %s",
                      type_to_string(c));
        /* The body always gets its own scope. */
        symtab_enter_scope(&symtab);
        check_stmt(n->then_b);
        check_stmt(n->else_b);
        symtab_exit_scope(&symtab);
        break;
    }

    case NODE_WHILE: {
        Type c = check_expr(n->cond);
        if (c != TYPE_ERROR && c != TYPE_BOOL)
            sem_error(n->line, "condition of 'while' must be bool, got %s",
                      type_to_string(c));
        symtab_enter_scope(&symtab);
        check_stmt(n->body);
        symtab_exit_scope(&symtab);
        break;
    }

    case NODE_PRINT:
        check_expr(n->value);      /* any type may be printed */
        break;

    case NODE_BLOCK:
        symtab_enter_scope(&symtab);
        for (i = 0; i < n->stmt_count; i++)
            check_stmt(n->stmts[i]);
        symtab_exit_scope(&symtab);
        break;

    case NODE_PROGRAM:
        /* The global scope was opened by symtab_init(). */
        for (i = 0; i < n->stmt_count; i++)
            check_stmt(n->stmts[i]);
        break;

    default:
        break;
    }
}

/* ------------------------------------------------------------------ */
/* Entry point                                                         */
/* ------------------------------------------------------------------ */

int semantic_analyze(Node *root)
{
    sem_symbols_clear();               /* start from an empty table    */
    symtab_init(&symtab);
    check_stmt(root);
    symtab_destroy(&symtab);
    return error_count(PHASE_SEMANTIC);
}
