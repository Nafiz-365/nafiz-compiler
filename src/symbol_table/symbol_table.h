/*
 * symbol_table.h - nested-scope symbol table for the Nafiz mini-language.
 *
 * The table is a stack of scopes.  Each scope holds a linked list of
 * symbols.  A symbol records exactly what the spec requires:
 *     name, type, scope (id where it was declared), line_declared.
 *
 * enter_scope()/exit_scope() push and pop scopes, so a variable declared
 * inside `if`, `while` or `{ ... }` is no longer *visible* once its block
 * ends.  Closed scopes are kept (but hidden) so the semantic analyzer can
 * still say "x was declared at line L in scope S" for scope-violation
 * diagnostics - that is the difference between "undeclared" and "out of
 * scope".
 */
#ifndef SYMBOL_TABLE_H
#define SYMBOL_TABLE_H

#include "ast/ast.h"

typedef struct Symbol {
    char *name;
    Type type;
    int scope;              /* scope id in which the symbol was declared */
    int line_declared;      /* source line of the declaration            */
    struct Symbol *next;    /* next symbol in the same scope             */
} Symbol;

typedef struct Scope {
    int id;                 /* unique, monotonically increasing          */
    Symbol *symbols;        /* singly linked list (insertion at head)    */
    struct Scope *prev;     /* enclosing scope (open-scope stack)        */
    struct Scope *all_next; /* next scope ever created (diagnostics)     */
} Scope;

typedef struct SymTab {
    Scope *current;         /* innermost *open* scope                    */
    Scope *all_scopes;      /* every scope ever opened (newest first)    */
    int next_scope_id;      /* id generator                              */
} SymTab;

/* Result of an insertion attempt. */
typedef enum {
    SYM_OK,
    SYM_REDECL            /* same name already declared in this scope   */
} InsertResult;

void  symtab_init(SymTab *t);        /* creates the global scope (id 0) */
void  symtab_destroy(SymTab *t);     /* frees every scope and symbol    */

void  symtab_enter_scope(SymTab *t); /* open a new inner scope          */
void  symtab_exit_scope(SymTab *t);  /* close the innermost scope       */
int   symtab_current_scope(const SymTab *t); /* current scope id        */

InsertResult symtab_insert(SymTab *t, const char *name, Type type, int line);

/* Visible lookup: innermost open scope first, then outwards. */
Symbol *symtab_lookup(SymTab *t, const char *name);

/* Current-scope-only lookup (used for the redeclaration check). */
Symbol *symtab_lookup_current(SymTab *t, const char *name);

/* Search *every* scope ever opened (newest first), including closed ones.
 * Used only to build the "declared at line L in scope S" half of a
 * scope-violation message. */
Symbol *symtab_lookup_all(SymTab *t, const char *name);

#endif /* SYMBOL_TABLE_H */
