%option noyywrap nodefault yylineno

%{
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "parser.tab.h"

static YY_BUFFER_STATE source_buffer;

void lexer_set_source(const char *source)
{
    source_buffer = yy_scan_string(source);
}

void lexer_reset_source(void)
{
    yy_delete_buffer(source_buffer);
}
%}

DIGIT       [0-9]
LETTER      [A-Za-z_]
IDENTIFIER  {LETTER}({LETTER}|{DIGIT})*

%%

"//"[^\n]*              { /* discard line comment */ }
"/*"([^*]|\*+[^*/])*"*/" { /* discard block comment */ }

"int"                   { return INT; }
"float"                 { return FLOAT; }
"bool"                  { return BOOL; }
"if"                    { return IF; }
"else"                  { return ELSE; }
"while"                 { return WHILE; }
"print"                 { return PRINT; }
"true"                  { yylval.bool_value = 1; return BOOL_LIT; }
"false"                 { yylval.bool_value = 0; return BOOL_LIT; }

{DIGIT}+\.{DIGIT}+      { yylval.float_value = strtod(yytext, NULL); return FLOAT_LIT; }
{DIGIT}+                { yylval.int_value = strtol(yytext, NULL, 10); return INT_LIT; }
{IDENTIFIER}            { yylval.text = strdup(yytext); return ID; }

"=="                    { return EQ; }
"!="                    { return NE; }
"<="                    { return LE; }
">="                    { return GE; }
"&&"                    { return AND; }
"||"                    { return OR; }
"+"                     { return PLUS; }
"-"                     { return MINUS; }
"*"                     { return STAR; }
"/"                     { return SLASH; }
"%"                     { return PERCENT; }
"<"                     { return LT; }
">"                     { return GT; }
"!"                     { return NOT; }
"="                     { return ASSIGN; }
";"                     { return SEMICOLON; }
"{"                     { return LBRACE; }
"}"                     { return RBRACE; }
"("                     { return LPAREN; }
")"                     { return RPAREN; }

[ \t\r\n]+              { /* discard whitespace */ }
"/*"                    { error_report(PHASE_LEXICAL, yylineno, "unterminated block comment"); }
.                       { error_report(PHASE_LEXICAL, yylineno, "invalid character '%c'", yytext[0]); }

%%
