/*
 * lexer.h - Indentation-aware lexer for Nafiz-365.
 *
 * Emits Python-style TOK_INDENT, TOK_DEDENT, and TOK_NEWLINE tokens at
 * top-level / block boundaries while ignoring newlines inside (...) and [...].
 */
#ifndef LEXER_H
#define LEXER_H

#include <stdbool.h>

typedef enum {
    TOK_EOF = 0,
    TOK_NEWLINE,
    TOK_INDENT,
    TOK_DEDENT,

    /* Identifiers & literals */
    TOK_ID,
    TOK_INT_LIT,
    TOK_FLOAT_LIT,
    TOK_BOOL_LIT,
    TOK_STR_LIT,

    /* Keywords */
    TOK_LET,
    TOK_FN,
    TOK_STRUCT,
    TOK_RETURN,
    TOK_IF,
    TOK_ELIF,
    TOK_ELSE,
    TOK_WHILE,
    TOK_FOR,
    TOK_IN,
    TOK_BREAK,
    TOK_CONTINUE,
    TOK_INT,
    TOK_FLOAT,
    TOK_BOOL,
    TOK_STR,
    TOK_VOID,
    TOK_AND,
    TOK_OR,
    TOK_NOT,

    /* Operators & delimiters */
    TOK_PLUS,
    TOK_MINUS,
    TOK_STAR,
    TOK_SLASH,
    TOK_PERCENT,
    TOK_EQ,
    TOK_NE,
    TOK_LT,
    TOK_GT,
    TOK_LE,
    TOK_GE,
    TOK_ANDAND,
    TOK_OROR,
    TOK_BANG,
    TOK_ASSIGN,
    TOK_ARROW,      /* -> */
    TOK_DOTDOT,     /* .. */
    TOK_LPAREN,
    TOK_RPAREN,
    TOK_LBRACKET,
    TOK_RBRACKET,
    TOK_COLON,
    TOK_COMMA,
    TOK_DOT
} TokenKind;

typedef struct {
    TokenKind kind;
    int line;
    char *lexeme;     /* identifier, string literal text, or token label */
    long int_val;
    double float_val;
    bool bool_val;
} Token;

typedef struct {
    Token *items;
    int count;
    int cap;
} TokenList;

void        lex_tokenize(const char *source, TokenList *out);
void        token_list_free(TokenList *list);
const char *token_kind_name(TokenKind kind);

#endif /* LEXER_H */
