/*
 * lexer.l - Flex specification for the Nafiz mini-language.
 *
 *  - %option yylineno keeps `yylineno` in sync with the input line.
 *  - YY_USER_ACTION copies that line number into the Bison location
 *    (`yylloc`) before every token, so parser actions can use @1/@2/...
 *    to give AST nodes exact line numbers.
 *  - Invalid characters are reported as "Lexical error at line N: ..."
 *    and then *skipped*, so one bad character does not stop the scan.
 *  - Comments (single-line and block) match and are discarded: they have
 *    no action, hence they produce no token.
 */
%{
#include <stdio.h>
#include <stdlib.h>

#include "parser.tab.h"     /* token codes + YYSTYPE union            */
#include "ast/ast.h"        /* xstrdup                                */
#include "common/common.h"  /* error_report()                         */

/* Sync the parser's location with the lexer's line counter.  Every token
 * in this language fits on a single line, so first_line == last_line. */
#define YY_USER_ACTION yylloc.first_line = yylloc.last_line = yylineno;
%}

/* no yywrap() -> -lfl not required; yylineno tracks the input line;
 * nounput/noinput silence unused-variable warnings. */
%option noyywrap
%option yylineno
%option nounput
%option noinput
%%

    /* ---------------- keywords ---------------- */
"int"       { return T_KW_INT; }
"float"     { return T_KW_FLOAT; }
"bool"      { return T_KW_BOOL; }
"if"        { return T_IF; }
"else"      { return T_ELSE; }
"while"     { return T_WHILE; }
"print"     { return T_PRINT; }

    /* ---------------- literals ---------------- */
"true"      { yylval.bval = true;  return T_BOOL_LIT; }
"false"     { yylval.bval = false; return T_BOOL_LIT; }

    /* float must be tried before int: longest match wins for "5.5",
     * and "5" alone still falls through to the int rule below.        */
[0-9]+\.[0-9]+  { yylval.fval = atof(yytext); return T_FLOAT_LIT; }
[0-9]+          { yylval.ival = strtol(yytext, NULL, 10); return T_INT_LIT; }

    /* ---------------- multi-char operators first ---------------- */
"&&"        { return T_AND; }
"||"        { return T_OR; }
"=="        { return T_EQ; }
"!="        { return T_NE; }
"<="        { return T_LE; }
">="        { return T_GE; }

    /* ---------------- single-char operators ---------------- */
"!"         { return T_NOT; }
"<"         { return T_LT; }
">"         { return T_GT; }
"+"         { return T_PLUS; }
"-"         { return T_MINUS; }
"*"         { return T_STAR; }
"/"         { return T_SLASH; }
"%"         { return T_PERCENT; }
"="         { return T_ASSIGN; }
"("         { return T_LPAREN; }
")"         { return T_RPAREN; }
"{"         { return T_LBRACE; }
"}"         { return T_RBRACE; }
";"         { return T_SEMI; }

    /* ---------------- comments (discarded) ---------------- */
"//".*                          { /* single-line comment */ }
"/*"([^*]|\*+[^*/])*\*+"/"      { /* block comment, may span lines:
                                     yylineno already counted them */ }

    /* ---------------- identifiers ---------------- */
[a-zA-Z_][a-zA-Z0-9_]*  { yylval.sval = xstrdup(yytext); return T_ID; }

    /* ---------------- whitespace ---------------- */
\r?\n       { /* line break: yylineno already updated */ }
[ \t]+      { /* skip spaces and tabs */ }

    /* ---------------- everything else ---------------- */
. {
    /* recorded as { phase: lexical, line, message } and, in human
     * mode, printed immediately as "Lexical error at line N: ..." */
    error_report(PHASE_LEXICAL, yylineno,
                 "invalid character '%c'", yytext[0]);
    /* skip the character and keep scanning */
}

%%
