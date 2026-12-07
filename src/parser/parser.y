/*
 * parser.y - Bison grammar (CFG) for the Nafiz mini-language.
 *
 * Highlights:
 *  - Operator precedence/associativity is declared with %left/%right, so
 *    the expression rules themselves stay conflict-free (classic
 *    precedence-climbing): lowest precedence first, unary highest.
 *  - The dangling-else ambiguity is resolved with the textbook trick:
 *    %nonassoc T_THEN / %nonassoc T_ELSE, where the ELSE token has
 *    higher precedence than the then-part production, so the parser
 *    always shifts and binds `else` to the *nearest* `if`.
 *  - Every production carries a @n location from the lexer, so AST nodes
 *    get exact line numbers.
 *  - Basic error recovery: `error` productions discard a broken statement
 *    up to the next ';' (or a whole broken block), call yyerrok so the
 *    next problem is reported too, and yield a NULL statement that the
 *    list builders ignore.
 */
%{
#include <stdio.h>
#include <stdlib.h>

#include "ast/ast.h"

int yylex(void);
void yyerror(const char *msg);

extern int yylineno;              /* provided by %option yylineno      */
extern int syntax_error_count;    /* defined in main.c                 */

/* Root of the AST (defined here, read by main.c after a clean parse). */
Node *g_ast = NULL;
%}

/* Put ast.h into parser.tab.h so the %union is valid for every
 * includer (the lexer needs it too). */
%code requires {
#include "ast/ast.h"
}

%define parse.error verbose    /* "unexpected X, expecting Y" messages */
%locations                    /* enable @1, @2, ... line tracking      */

%union {
    long   ival;
    double fval;
    bool   bval;
    char  *sval;
    Node  *node;
    Type   type;
}

/* ------------------------------------------------------------------ */
/* Tokens (human-readable aliases appear in syntax-error messages)     */
/* ------------------------------------------------------------------ */
%token <sval>  T_ID         "identifier"
%token <ival>  T_INT_LIT    "integer literal"
%token <fval>  T_FLOAT_LIT  "float literal"
%token <bval>  T_BOOL_LIT   "boolean literal"
%token T_KW_INT   "int"
%token T_KW_FLOAT "float"
%token T_KW_BOOL  "bool"
%token T_IF       "if"
%token T_ELSE     "else"
%token T_WHILE    "while"
%token T_PRINT    "print"
%token T_PLUS     "+"
%token T_MINUS    "-"
%token T_STAR     "*"
%token T_SLASH    "/"
%token T_PERCENT  "%"
%token T_LT       "<"
%token T_GT       ">"
%token T_LE       "<="
%token T_GE       ">="
%token T_EQ       "=="
%token T_NE       "!="
%token T_AND      "&&"
%token T_OR       "||"
%token T_NOT      "!"
%token T_ASSIGN   "="
%token T_LPAREN   "("
%token T_RPAREN   ")"
%token T_LBRACE   "{"
%token T_RBRACE   "}"
%token T_SEMI     ";"

/* ------------------------------------------------------------------ */
/* Precedence, lowest to highest.  This single table resolves every     */
/* shift/reduce conflict in `expr` (associativity + precedence).        */
/* ------------------------------------------------------------------ */
%left  T_OR                    /* ||            */
%left  T_AND                   /* &&            */
%left  T_EQ T_NE               /* == !=         */
%left  T_LT T_GT T_LE T_GE     /* < > <= >=     */
%left  T_PLUS T_MINUS          /* + -           */
%left  T_STAR T_SLASH T_PERCENT/* * / %         */
%precedence T_NOT T_UMINUS     /* ! and unary -  */

/* Dangling-else: ELSE binds tighter than an open then-part (T_THEN),
 * so the parser *shifts* the else and attaches it to the innermost if. */
%precedence T_THEN
%precedence T_ELSE

/* Non-terminals that carry a semantic value. */
%type <node> program stmt_list stmt decl_stmt assign_stmt
%type <node> if_stmt while_stmt print_stmt block expr
%type <type> type_spec

%start program

%%

/* ------------------------------------------------------------------ */
/* Program = non-empty list of statements.                             */
/* ------------------------------------------------------------------ */
program
    : stmt_list
        { g_ast = ast_list_to_node($1, NODE_PROGRAM, @1.first_line); }
    ;

/* stmt_list is built inside a temporary block shell that statements are
 * appended to; the shell is later converted to PROGRAM or BLOCK. */
stmt_list
    : stmt_list stmt
        { if ($2) ast_add_stmt($1, $2); $$ = $1; }
    | stmt
        { $$ = ast_new(NODE_BLOCK, @1.first_line);
          if ($1) ast_add_stmt($$, $1); }
    ;

/* ------------------------------------------------------------------ */
/* Statements                                                          */
/* ------------------------------------------------------------------ */
stmt
    : decl_stmt
    | assign_stmt
    | if_stmt
    | while_stmt
    | print_stmt
    | block
    /* --- error recovery: throw away a broken statement up to ';' --- */
    | error T_SEMI
        { $$ = NULL; yyerrok; }
    ;

type_spec
    : T_KW_INT   { $$ = TYPE_INT; }
    | T_KW_FLOAT { $$ = TYPE_FLOAT; }
    | T_KW_BOOL  { $$ = TYPE_BOOL; }
    ;

decl_stmt
    : type_spec T_ID T_SEMI
        { $$ = ast_var_decl($1, $2, NULL, @1.first_line); }
    | type_spec T_ID T_ASSIGN expr T_SEMI
        { $$ = ast_var_decl($1, $2, $4, @1.first_line); }
    ;

assign_stmt
    : T_ID T_ASSIGN expr T_SEMI
        { $$ = ast_assign($1, $3, @1.first_line); }
    ;

print_stmt
    : T_PRINT expr T_SEMI
        { $$ = ast_print($2, @1.first_line); }
    ;

/* The %prec T_THEN on the first if-rule gives that production the lower
 * precedence; combined with %nonassoc T_ELSE above, the shift/reduce
 * conflict on `else` is resolved in favour of shifting (innermost if). */
if_stmt
    : T_IF T_LPAREN expr T_RPAREN stmt %prec T_THEN
        { $$ = ast_if($3, $5, NULL, @1.first_line); }
    | T_IF T_LPAREN expr T_RPAREN stmt T_ELSE stmt
        { $$ = ast_if($3, $5, $7, @1.first_line); }
    ;

while_stmt
    : T_WHILE T_LPAREN expr T_RPAREN stmt
        { $$ = ast_while($3, $5, @1.first_line); }
    ;

block
    : T_LBRACE T_RBRACE
        { $$ = ast_new(NODE_BLOCK, @1.first_line); }
    | T_LBRACE stmt_list T_RBRACE
        { $$ = ast_list_to_node($2, NODE_BLOCK, @1.first_line); }
    /* --- error recovery: throw away a broken block --- */
    | T_LBRACE error T_RBRACE
        { $$ = ast_new(NODE_BLOCK, @1.first_line); yyerrok; }
    ;

/* ------------------------------------------------------------------ */
/* Expressions (precedence comes from the declarations above)          */
/* ------------------------------------------------------------------ */
expr
    : T_INT_LIT               { $$ = ast_int_lit($1, @1.first_line); }
    | T_FLOAT_LIT             { $$ = ast_float_lit($1, @1.first_line); }
    | T_BOOL_LIT              { $$ = ast_bool_lit($1, @1.first_line); }
    | T_ID                    { $$ = ast_var_ref($1, @1.first_line); }
    | T_LPAREN expr T_RPAREN  { $$ = $2; }

    | expr T_PLUS   expr      { $$ = ast_binop(OP_ADD, $1, $3, @1.first_line); }
    | expr T_MINUS  expr      { $$ = ast_binop(OP_SUB, $1, $3, @1.first_line); }
    | expr T_STAR   expr      { $$ = ast_binop(OP_MUL, $1, $3, @1.first_line); }
    | expr T_SLASH  expr      { $$ = ast_binop(OP_DIV, $1, $3, @1.first_line); }
    | expr T_PERCENT expr     { $$ = ast_binop(OP_MOD, $1, $3, @1.first_line); }

    | expr T_LT  expr         { $$ = ast_binop(OP_LT, $1, $3, @1.first_line); }
    | expr T_GT  expr         { $$ = ast_binop(OP_GT, $1, $3, @1.first_line); }
    | expr T_LE  expr         { $$ = ast_binop(OP_LE, $1, $3, @1.first_line); }
    | expr T_GE  expr         { $$ = ast_binop(OP_GE, $1, $3, @1.first_line); }
    | expr T_EQ  expr         { $$ = ast_binop(OP_EQ, $1, $3, @1.first_line); }
    | expr T_NE  expr         { $$ = ast_binop(OP_NE, $1, $3, @1.first_line); }

    | expr T_AND  expr        { $$ = ast_binop(OP_AND, $1, $3, @1.first_line); }
    | expr T_OR   expr        { $$ = ast_binop(OP_OR, $1, $3, @1.first_line); }

    | T_MINUS expr %prec T_UMINUS
        { $$ = ast_unop(OP_NEG, $2, @1.first_line); }
    | T_NOT expr
        { $$ = ast_unop(OP_NOT, $2, @1.first_line); }
    ;

%%
/* ------------------------------------------------------------------ */
/* yyerror: Bison calls this for every syntax error.  `yylineno` holds  */
/* the line of the unexpected token, so the message is line-numbered.   */
/* ------------------------------------------------------------------ */
void yyerror(const char *msg)
{
    syntax_error_count++;
    printf("Syntax error at line %d: %s\n", yylineno, msg);
}
