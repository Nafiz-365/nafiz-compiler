/*
 * symbol_table.c - implementation of the nested-scope symbol table.
 *
 * Complexity is O(n) per operation with n = symbols in one scope, which is
 * plenty for a mini-language and keeps the code short and reviewable.
 * Scope ids start at 0 for the global scope and increase by one per
 * enter_scope(); they appear only in error messages.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "symbol_table.h"

/* ------------------------------------------------------------------ */
/* Scope plumbing                                                      */
/* ------------------------------------------------------------------ */

static Scope *scope_new(int id, Scope *prev, Scope *all_next)
{
    Scope *s = (Scope *)calloc(1, sizeof(Scope));
    if (!s) {
        fprintf(stderr, "fatal: out of memory\n");
        exit(1);
    }
    s->id = id;
    s->prev = prev;
    s->all_next = all_next;
    return s;
}

static void scope_free_symbols(Scope *s)
{
    Symbol *sym = s->symbols;
    while (sym) {
        Symbol *next = sym->next;
        free(sym->name);
        free(sym);
        sym = next;
    }
    s->symbols = NULL;
}

void symtab_init(SymTab *t)
{
    t->next_scope_id = 0;
    t->current = scope_new(0, NULL, NULL);   /* global scope */
    t->all_scopes = t->current;
}

void symtab_destroy(SymTab *t)
{
    Scope *s = t->all_scopes;
    while (s) {
        Scope *next = s->all_next;
        scope_free_symbols(s);
        free(s);
        s = next;
    }
    t->all_scopes = NULL;
    t->current = NULL;
}

void symtab_enter_scope(SymTab *t)
{
    int id = ++t->next_scope_id;
    /* New scope becomes the head of the all-scopes list (newest first). */
    t->current = scope_new(id, t->current, t->all_scopes);
    t->all_scopes = t->current;
}

void symtab_exit_scope(SymTab *t)
{
    /* Pop the stack but keep the scope (hidden) for diagnostics. */
    if (t->current && t->current->prev)
        t->current = t->current->prev;
}

int symtab_current_scope(const SymTab *t)
{
    return t->current->id;
}

/* ------------------------------------------------------------------ */
/* Insert / lookup                                                     */
/* ------------------------------------------------------------------ */

InsertResult symtab_insert(SymTab *t, const char *name, Type type, int line)
{
    Symbol *sym;

    /* Spec: redeclaration is only an error *within the same scope*.
     * Re-declaring in an inner scope is legal shadowing. */
    if (symtab_lookup_current(t, name) != NULL)
        return SYM_REDECL;

    sym = (Symbol *)malloc(sizeof(Symbol));
    if (!sym) {
        fprintf(stderr, "fatal: out of memory\n");
        exit(1);
    }
    sym->name = xstrdup(name);
    sym->type = type;
    sym->scope = t->current->id;
    sym->line_declared = line;
    sym->next = t->current->symbols;
    t->current->symbols = sym;
    return SYM_OK;
}

/* Walk one scope's list looking for `name`. */
static Symbol *scope_find(Scope *s, const char *name)
{
    Symbol *sym;
    for (sym = s->symbols; sym; sym = sym->next)
        if (strcmp(sym->name, name) == 0)
            return sym;
    return NULL;
}

Symbol *symtab_lookup(SymTab *t, const char *name)
{
    Scope *s;
    for (s = t->current; s; s = s->prev) {   /* innermost -> outermost */
        Symbol *sym = scope_find(s, name);
        if (sym)
            return sym;
    }
    return NULL;
}

Symbol *symtab_lookup_current(SymTab *t, const char *name)
{
    return scope_find(t->current, name);
}

Symbol *symtab_lookup_all(SymTab *t, const char *name)
{
    Scope *s;
    /* all_scopes is newest-first, so the most relevant (innermost /
     * most recently closed) declaration wins. */
    for (s = t->all_scopes; s; s = s->all_next) {
        Symbol *sym = scope_find(s, name);
        if (sym)
            return sym;
    }
    return NULL;
}
