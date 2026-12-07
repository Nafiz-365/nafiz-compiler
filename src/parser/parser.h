/*
 * parser.h - Recursive-Descent + Pratt expression parser for Nafiz-365.
 */
#ifndef PARSER_H
#define PARSER_H

#include "ast/ast.h"
#include "lexer/lexer.h"

Node *parse_tokens(const TokenList *tokens);

#endif /* PARSER_H */
