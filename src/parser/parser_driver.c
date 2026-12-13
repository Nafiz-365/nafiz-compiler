#include "parser/parser.h"

extern void lexer_set_source(const char *source);
extern void lexer_reset_source(void);
extern int yyparse(void);
extern Node *g_ast;

Node *parse_source(const char *source)
{
    lexer_set_source(source);
    g_ast = NULL;
    yyparse();
    lexer_reset_source();
    return g_ast ? g_ast : ast_new(NODE_PROGRAM, 1);
}
