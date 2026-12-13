%code requires
{
#include "ast/ast.h"
}

%{
#include <stdio.h>
#include <stdlib.h>
#include "ast/ast.h"
#include "common.h"

extern int yylex(void);
extern int yylineno;

Node *g_ast = NULL;

void yyerror(const char *message)
{
    error_report(PHASE_SYNTAX, yylineno, "%s", message);
}
%}

%union {
    char *text;
    long int_value;
    double float_value;
    int bool_value;
    Node *node;
    Type *type;
}

%token <text> ID
%token <int_value> INT_LIT
%token <float_value> FLOAT_LIT
%token <bool_value> BOOL_LIT
%token INT FLOAT BOOL IF ELSE WHILE PRINT
%token EQ NE LE GE AND OR
%token PLUS MINUS STAR SLASH PERCENT LT GT NOT ASSIGN
%token SEMICOLON LBRACE RBRACE LPAREN RPAREN

%type <node> program statement_list statement declaration assignment print_statement
%type <node> if_statement while_statement block
%type <node> expression logical_or logical_and equality relational additive multiplicative unary primary
%type <type> type_name

%left OR
%left AND
%left EQ NE
%left LT GT LE GE
%left PLUS MINUS
%left STAR SLASH PERCENT
%right NOT
%right UMINUS

%%

program:
    statement_list
    {
        g_ast = $1;
        g_ast->kind = NODE_PROGRAM;
        g_ast->line = 1;
    }
    ;

statement_list:
    %empty { $$ = ast_new(NODE_BLOCK, yylineno); }
  | statement_list statement
    {
        if ($2) ast_push_item($1, $2);
        $$ = $1;
    }
  ;

statement:
    declaration         { $$ = $1; }
  | assignment          { $$ = $1; }
  | print_statement     { $$ = $1; }
  | if_statement        { $$ = $1; }
  | while_statement     { $$ = $1; }
  | error SEMICOLON     { yyerrok; $$ = NULL; }
  ;

declaration:
    type_name ID SEMICOLON
    {
        $$ = ast_var_decl($2, $1, NULL, yylineno);
        free($2);
    }
  ;

type_name:
    INT   { $$ = type_prim(TY_INT); }
  | FLOAT { $$ = type_prim(TY_FLOAT); }
  | BOOL  { $$ = type_prim(TY_BOOL); }
  ;

assignment:
    ID ASSIGN expression SEMICOLON
    {
        Node *target = ast_var_ref($1, yylineno);
        $$ = ast_assign(target, $3, yylineno);
        free($1);
    }
  ;

print_statement:
    PRINT expression SEMICOLON
    {
        Node *call = ast_call("print", yylineno);
        ast_push_item(call, $2);
        $$ = ast_expr_stmt(call, yylineno);
    }
  ;

if_statement:
    IF LPAREN expression RPAREN block
    { $$ = ast_if($3, $5, NULL, yylineno); }
  | IF LPAREN expression RPAREN block ELSE block
    { $$ = ast_if($3, $5, $7, yylineno); }
  ;

while_statement:
    WHILE LPAREN expression RPAREN block
    { $$ = ast_while($3, $5, yylineno); }
  ;

block:
    LBRACE statement_list RBRACE
    { $$ = $2; $2->kind = NODE_BLOCK; $2->line = yylineno; }
  ;

expression:
    logical_or { $$ = $1; }
  ;

logical_or:
    logical_and { $$ = $1; }
  | logical_or OR logical_and
    { $$ = ast_binop(OP_OR, $1, $3, yylineno); }
  ;

logical_and:
    equality { $$ = $1; }
  | logical_and AND equality
    { $$ = ast_binop(OP_AND, $1, $3, yylineno); }
  ;

equality:
    relational { $$ = $1; }
  | equality EQ relational
    { $$ = ast_binop(OP_EQ, $1, $3, yylineno); }
  | equality NE relational
    { $$ = ast_binop(OP_NE, $1, $3, yylineno); }
  ;

relational:
    additive { $$ = $1; }
  | relational LT additive
    { $$ = ast_binop(OP_LT, $1, $3, yylineno); }
  | relational GT additive
    { $$ = ast_binop(OP_GT, $1, $3, yylineno); }
  | relational LE additive
    { $$ = ast_binop(OP_LE, $1, $3, yylineno); }
  | relational GE additive
    { $$ = ast_binop(OP_GE, $1, $3, yylineno); }
  ;

additive:
    multiplicative { $$ = $1; }
  | additive PLUS multiplicative
    { $$ = ast_binop(OP_ADD, $1, $3, yylineno); }
  | additive MINUS multiplicative
    { $$ = ast_binop(OP_SUB, $1, $3, yylineno); }
  ;

multiplicative:
    unary { $$ = $1; }
  | multiplicative STAR unary
    { $$ = ast_binop(OP_MUL, $1, $3, yylineno); }
  | multiplicative SLASH unary
    { $$ = ast_binop(OP_DIV, $1, $3, yylineno); }
  | multiplicative PERCENT unary
    { $$ = ast_binop(OP_MOD, $1, $3, yylineno); }
  ;

unary:
    primary { $$ = $1; }
  | MINUS unary %prec UMINUS
    { $$ = ast_unop(OP_NEG, $2, yylineno); }
  | NOT unary
    { $$ = ast_unop(OP_NOT, $2, yylineno); }
  ;

primary:
    INT_LIT
    { $$ = ast_int_lit($1, yylineno); }
  | FLOAT_LIT
    { $$ = ast_float_lit($1, yylineno); }
  | BOOL_LIT
    { $$ = ast_bool_lit($1, yylineno); }
  | ID
    { $$ = ast_var_ref($1, yylineno); free($1); }
  | LPAREN expression RPAREN
    { $$ = $2; }
  ;

%%
