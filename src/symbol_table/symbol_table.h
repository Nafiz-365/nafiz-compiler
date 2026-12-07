/*
 * symbol_table.h - Nested-scope symbol table for Nafiz-365.
 *
 * Stores variables, functions, and struct definitions across nested scopes.
 * Closed scopes are retained (hidden) so out-of-scope variable references
 * produce precise scope-violation diagnostics.
 */
#ifndef SYMBOL_TABLE_H
#define SYMBOL_TABLE_H

#include "ast/ast.h"

typedef enum {
    SYM_VAR,
    SYM_FN,
    SYM_STRUCT
} SymKind;

typedef struct Symbol {
    char *name;
    SymKind kind;
    Type *type;             /* var type, fn return type, or struct type */
    FieldParam *params;     /* copied fn params or struct fields        */
    int param_count;
    int scope;
    int line_declared;
    struct Symbol *next;
} Symbol;

typedef struct Scope {
    int id;
    Symbol *symbols;
    struct Scope *prev;
    struct Scope *all_next;
} Scope;

typedef struct SymTab {
    Scope *current;
    Scope *all_scopes;
    int next_scope_id;
} SymTab;

typedef enum {
    SYM_OK,
    SYM_REDECL
} InsertResult;

void  symtab_init(SymTab *t);
void  symtab_destroy(SymTab *t);
void  symtab_enter_scope(SymTab *t);
void  symtab_exit_scope(SymTab *t);
int   symtab_current_scope(const SymTab *t);

InsertResult symtab_insert(SymTab *t, const char *name, SymKind kind,
                           Type *type, const FieldParam *params,
                           int param_count, int line, Symbol **out_sym);

Symbol *symtab_lookup(SymTab *t, const char *name);
Symbol *symtab_lookup_current(SymTab *t, const char *name);
Symbol *symtab_lookup_all(SymTab *t, const char *name);

#endif /* SYMBOL_TABLE_H */
