/*
 * semantic.h - Semantic analysis & static type inference for Nafiz-365.
 */
#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "ast/ast.h"

typedef struct {
    char *name;
    char *type;
    int scope;
    int line;
} SemSymbol;

int              semantic_analyze(Node *root);
int              sem_symbol_count(void);
const SemSymbol *sem_symbol_at(int idx);
void             sem_symbols_clear(void);

#endif /* SEMANTIC_H */
