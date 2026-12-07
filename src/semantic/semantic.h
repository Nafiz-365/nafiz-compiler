/*
 * semantic.h - semantic analysis (type checking + scope checking).
 */
#ifndef SEMANTIC_H
#define SEMANTIC_H

#include "ast/ast.h"

/*
 * Walk the whole AST with the nested-scope symbol table, print one
 * line-numbered "Semantic error at line N: ..." message per problem and
 * return the number of errors found (0 = program is semantically valid).
 */
int semantic_analyze(Node *root);

#endif /* SEMANTIC_H */
