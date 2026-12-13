/*
 * parser.h - Bison parser interface for the mini language.
 */
#ifndef PARSER_H
#define PARSER_H

#include "ast/ast.h"
Node *parse_source(const char *source);

#endif /* PARSER_H */
