/*
 * semantic.h - semantic analysis (type checking + scope checking).
 *
 * Besides counting errors, the analyzer records every *successful*
 * declaration so the driver can serialise the symbol table for the
 * --json output: { name, type, scope, line_declared }.
 */
#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "ast/ast.h"

/* One recorded declaration (as it appears in the JSON symbol_table). */
typedef struct {
    char *name;
    Type type;
    int scope;          /* scope id where the symbol was declared      */
    int line;           /* line_declared                               */
} SemSymbol;

/*
 * Walk the whole AST with the nested-scope symbol table, report one
 * line-numbered semantic error per problem and return the number of
 * errors found (0 = program is semantically valid).
 */
int semantic_analyze(Node *root);

/* Access to the recorded symbol table (valid until sem_symbols_clear). */
int sem_symbol_count(void);
const SemSymbol *sem_symbol_at(int idx);

/* Free all recorded symbols (called once by the driver at exit). */
void sem_symbols_clear(void);

#endif /* SEMANTIC_H */
