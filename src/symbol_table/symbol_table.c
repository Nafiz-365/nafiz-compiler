/*
 * symbol_table.c - Implementation of nested-scope symbol table for Nafiz-365.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "symbol_table/symbol_table.h"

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

static void free_symbol(Symbol *sym)
{
    int i;
    free(sym->name);
    for (i = 0; i < sym->param_count; i++)
        free(sym->params[i].name);
    free(sym->params);
    free(sym);
}

void symtab_init(SymTab *t)
{
    t->next_scope_id = 0;
    t->current = scope_new(0, NULL, NULL);
    t->all_scopes = t->current;
}

void symtab_destroy(SymTab *t)
{
    Scope *s = t->all_scopes;
    while (s) {
        Scope *next = s->all_next;
        Symbol *sym = s->symbols;
        while (sym) {
            Symbol *sn = sym->next;
            free_symbol(sym);
            sym = sn;
        }
        free(s);
        s = next;
    }
    t->all_scopes = NULL;
    t->current = NULL;
}

void symtab_enter_scope(SymTab *t)
{
    int id = ++t->next_scope_id;
    t->current = scope_new(id, t->current, t->all_scopes);
    t->all_scopes = t->current;
}

void symtab_exit_scope(SymTab *t)
{
    if (t->current && t->current->prev)
        t->current = t->current->prev;
}

int symtab_current_scope(const SymTab *t)
{
    return t->current->id;
}

InsertResult symtab_insert(SymTab *t, const char *name, SymKind kind,
                           Type *type, const FieldParam *params,
                           int param_count, int line, Symbol **out_sym)
{
    Symbol *sym;
    int i;

    if (symtab_lookup_current(t, name) != NULL)
        return SYM_REDECL;

    sym = (Symbol *)calloc(1, sizeof(Symbol));
    if (!sym) {
        fprintf(stderr, "fatal: out of memory\n");
        exit(1);
    }
    sym->name = xstrdup(name);
    sym->kind = kind;
    sym->type = type;
    sym->scope = t->current->id;
    sym->line_declared = line;
    sym->param_count = param_count;
    if (param_count > 0 && params) {
        sym->params = (FieldParam *)calloc((size_t)param_count, sizeof(FieldParam));
        if (!sym->params) {
            fprintf(stderr, "fatal: out of memory\n");
            exit(1);
        }
        for (i = 0; i < param_count; i++) {
            sym->params[i].name = xstrdup(params[i].name);
            sym->params[i].type = params[i].type;
        }
    }
    sym->next = t->current->symbols;
    t->current->symbols = sym;
    if (out_sym)
        *out_sym = sym;
    return SYM_OK;
}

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
    for (s = t->current; s; s = s->prev) {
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
    for (s = t->all_scopes; s; s = s->all_next) {
        Symbol *sym = scope_find(s, name);
        if (sym)
            return sym;
    }
    return NULL;
}
