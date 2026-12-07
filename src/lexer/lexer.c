/*
 * lexer.c - Hand-written indentation-aware lexer for Nafiz-365.
 *
 * Handles:
 *  - Python-style indentation (INDENT / DEDENT / NEWLINE)
 *  - Line comments (# ... and // ...) and block comments (slash-star ... star-slash)
 *  - Integers, floats, range operator (0..10), escaped strings, identifiers
 *  - Keywords (let, fn, struct, return, if, elif, else, while, for, in, ...)
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lexer/lexer.h"
#include "common.h"

#define MAX_INDENT_DEPTH 128

static void push_token(TokenList *out, Token tok)
{
    if (out->count == out->cap) {
        out->cap = out->cap ? out->cap * 2 : 128;
        out->items = (Token *)realloc(out->items, sizeof(Token) * out->cap);
        if (!out->items) {
            fprintf(stderr, "fatal: out of memory\n");
            exit(1);
        }
    }
    out->items[out->count++] = tok;
}

static void emit_simple(TokenList *out, TokenKind kind, int line, const char *lex)
{
    Token t;
    memset(&t, 0, sizeof(t));
    t.kind = kind;
    t.line = line;
    t.lexeme = lex ? xstrdup(lex) : NULL;
    push_token(out, t);
}

static TokenKind lookup_keyword(const char *s, bool *is_bool, bool *bval)
{
    *is_bool = false;
    if (strcmp(s, "true") == 0)     { *is_bool = true; *bval = true;  return TOK_BOOL_LIT; }
    if (strcmp(s, "false") == 0)    { *is_bool = true; *bval = false; return TOK_BOOL_LIT; }
    if (strcmp(s, "let") == 0)      return TOK_LET;
    if (strcmp(s, "fn") == 0)       return TOK_FN;
    if (strcmp(s, "struct") == 0)   return TOK_STRUCT;
    if (strcmp(s, "return") == 0)   return TOK_RETURN;
    if (strcmp(s, "if") == 0)       return TOK_IF;
    if (strcmp(s, "elif") == 0)     return TOK_ELIF;
    if (strcmp(s, "else") == 0)     return TOK_ELSE;
    if (strcmp(s, "while") == 0)    return TOK_WHILE;
    if (strcmp(s, "for") == 0)      return TOK_FOR;
    if (strcmp(s, "in") == 0)       return TOK_IN;
    if (strcmp(s, "break") == 0)    return TOK_BREAK;
    if (strcmp(s, "continue") == 0) return TOK_CONTINUE;
    if (strcmp(s, "int") == 0)      return TOK_INT;
    if (strcmp(s, "float") == 0)    return TOK_FLOAT;
    if (strcmp(s, "bool") == 0)     return TOK_BOOL;
    if (strcmp(s, "str") == 0)      return TOK_STR;
    if (strcmp(s, "void") == 0)     return TOK_VOID;
    if (strcmp(s, "and") == 0)      return TOK_AND;
    if (strcmp(s, "or") == 0)       return TOK_OR;
    if (strcmp(s, "not") == 0)      return TOK_NOT;
    return TOK_ID;
}

void lex_tokenize(const char *source, TokenList *out)
{
    const char *p = source;
    int line = 1;
    int paren_depth = 0;
    bool at_line_start = true;
    bool line_has_tokens = false;

    int indent_stack[MAX_INDENT_DEPTH];
    int indent_top = 0;
    indent_stack[0] = 0;

    out->items = NULL;
    out->count = 0;
    out->cap = 0;

    while (*p != '\0') {
        /* Handle indentation at the start of a logical line. */
        if (at_line_start) {
            int spaces = 0;
            const char *q = p;
            while (*q == ' ' || *q == '\t') {
                spaces += (*q == '\t') ? 4 : 1;
                q++;
            }
            /* Skip blank lines and comment-only lines without changing indentation. */
            if (*q == '\r' || *q == '\n') {
                p = q;
                if (*p == '\r') p++;
                if (*p == '\n') { p++; line++; }
                continue;
            }
            if (*q == '#' || (q[0] == '/' && q[1] == '/')) {
                p = q;
                while (*p && *p != '\n') p++;
                continue;
            }
            if (q[0] == '/' && q[1] == '*') {
                p = q + 2;
                while (*p && !(p[0] == '*' && p[1] == '/')) {
                    if (*p == '\n') line++;
                    p++;
                }
                if (*p) p += 2;
                else error_report(PHASE_LEXICAL, line, "unterminated block comment");
                continue;
            }
            if (*q == '\0') {
                p = q;
                break;
            }

            p = q;
            at_line_start = false;

            if (paren_depth == 0) {
                int cur = indent_stack[indent_top];
                if (spaces > cur) {
                    if (indent_top + 1 >= MAX_INDENT_DEPTH) {
                        error_report(PHASE_LEXICAL, line, "maximum indentation depth exceeded");
                    } else {
                        indent_stack[++indent_top] = spaces;
                        emit_simple(out, TOK_INDENT, line, "<INDENT>");
                    }
                } else if (spaces < cur) {
                    while (indent_top > 0 && indent_stack[indent_top] > spaces) {
                        indent_top--;
                        emit_simple(out, TOK_DEDENT, line, "<DEDENT>");
                    }
                    if (indent_stack[indent_top] != spaces) {
                        error_report(PHASE_LEXICAL, line,
                                     "inconsistent indentation (got %d spaces, expected %d)",
                                     spaces, indent_stack[indent_top]);
                    }
                }
            }
        }

        /* Skip inline whitespace */
        if (*p == ' ' || *p == '\t' || *p == '\r') {
            p++;
            continue;
        }

        /* Newline */
        if (*p == '\n') {
            if (paren_depth == 0 && line_has_tokens) {
                emit_simple(out, TOK_NEWLINE, line, "<NEWLINE>");
                line_has_tokens = false;
            }
            p++;
            line++;
            at_line_start = true;
            continue;
        }

        /* Comments */
        if (*p == '#' || (p[0] == '/' && p[1] == '/')) {
            while (*p && *p != '\n') p++;
            continue;
        }
        if (p[0] == '/' && p[1] == '*') {
            int start_line = line;
            p += 2;
            while (*p && !(p[0] == '*' && p[1] == '/')) {
                if (*p == '\n') line++;
                p++;
            }
            if (*p) {
                p += 2;
            } else {
                error_report(PHASE_LEXICAL, start_line, "unterminated block comment");
            }
            continue;
        }

        line_has_tokens = true;

        /* String literal "..." */
        if (*p == '"') {
            StrBuf sb;
            int start_line = line;
            bool terminated = false;
            sb_init(&sb);
            p++; /* skip opening " */
            while (*p && *p != '\n') {
                if (*p == '"') {
                    terminated = true;
                    p++;
                    break;
                }
                if (*p == '\\') {
                    p++;
                    switch (*p) {
                    case 'n':  sb_append_char(&sb, '\n'); break;
                    case 't':  sb_append_char(&sb, '\t'); break;
                    case 'r':  sb_append_char(&sb, '\r'); break;
                    case '\\': sb_append_char(&sb, '\\'); break;
                    case '"':  sb_append_char(&sb, '"');  break;
                    case '0':  sb_append_char(&sb, '\0'); break;
                    case '\0': break;
                    default:
                        error_report(PHASE_LEXICAL, line, "unknown escape sequence '\\%c'", *p);
                        sb_append_char(&sb, *p);
                        break;
                    }
                    if (*p) p++;
                } else {
                    sb_append_char(&sb, *p);
                    p++;
                }
            }
            if (!terminated) {
                error_report(PHASE_LEXICAL, start_line, "unterminated string literal");
            }
            emit_simple(out, TOK_STR_LIT, start_line, sb.data);
            sb_free(&sb);
            continue;
        }

        /* Numbers: integer or float (careful not to eat 0..10 range!) */
        if (isdigit((unsigned char)*p)) {
            const char *start = p;
            while (isdigit((unsigned char)*p)) p++;
            if (*p == '.' && isdigit((unsigned char)p[1])) {
                char *text;
                Token t;
                p++; /* skip '.' */
                while (isdigit((unsigned char)*p)) p++;
                text = xstrndup(start, (size_t)(p - start));
                memset(&t, 0, sizeof(t));
                t.kind = TOK_FLOAT_LIT;
                t.line = line;
                t.lexeme = text;
                t.float_val = strtod(text, NULL);
                push_token(out, t);
            } else {
                char *text = xstrndup(start, (size_t)(p - start));
                Token t;
                memset(&t, 0, sizeof(t));
                t.kind = TOK_INT_LIT;
                t.line = line;
                t.lexeme = text;
                t.int_val = strtol(text, NULL, 10);
                push_token(out, t);
            }
            continue;
        }

        /* Identifiers and keywords */
        if (isalpha((unsigned char)*p) || *p == '_') {
            const char *start = p;
            char *word;
            bool is_bool = false, bval = false;
            TokenKind kw;
            Token t;
            while (isalnum((unsigned char)*p) || *p == '_') p++;
            word = xstrndup(start, (size_t)(p - start));
            kw = lookup_keyword(word, &is_bool, &bval);
            memset(&t, 0, sizeof(t));
            t.kind = kw;
            t.line = line;
            t.lexeme = word;
            if (is_bool) t.bool_val = bval;
            push_token(out, t);
            continue;
        }

        /* Two-character operators */
        if (p[0] == '=' && p[1] == '=') { emit_simple(out, TOK_EQ, line, "=="); p += 2; continue; }
        if (p[0] == '!' && p[1] == '=') { emit_simple(out, TOK_NE, line, "!="); p += 2; continue; }
        if (p[0] == '<' && p[1] == '=') { emit_simple(out, TOK_LE, line, "<="); p += 2; continue; }
        if (p[0] == '>' && p[1] == '=') { emit_simple(out, TOK_GE, line, ">="); p += 2; continue; }
        if (p[0] == '&' && p[1] == '&') { emit_simple(out, TOK_ANDAND, line, "&&"); p += 2; continue; }
        if (p[0] == '|' && p[1] == '|') { emit_simple(out, TOK_OROR, line, "||"); p += 2; continue; }
        if (p[0] == '-' && p[1] == '>') { emit_simple(out, TOK_ARROW, line, "->"); p += 2; continue; }
        if (p[0] == '.' && p[1] == '.') { emit_simple(out, TOK_DOTDOT, line, ".."); p += 2; continue; }

        /* Single-character operators and delimiters */
        switch (*p) {
        case '+': emit_simple(out, TOK_PLUS, line, "+"); break;
        case '-': emit_simple(out, TOK_MINUS, line, "-"); break;
        case '*': emit_simple(out, TOK_STAR, line, "*"); break;
        case '/': emit_simple(out, TOK_SLASH, line, "/"); break;
        case '%': emit_simple(out, TOK_PERCENT, line, "%"); break;
        case '<': emit_simple(out, TOK_LT, line, "<"); break;
        case '>': emit_simple(out, TOK_GT, line, ">"); break;
        case '!': emit_simple(out, TOK_BANG, line, "!"); break;
        case '=': emit_simple(out, TOK_ASSIGN, line, "="); break;
        case ':': emit_simple(out, TOK_COLON, line, ":"); break;
        case ',': emit_simple(out, TOK_COMMA, line, ","); break;
        case '.': emit_simple(out, TOK_DOT, line, "."); break;
        case '(':
            paren_depth++;
            emit_simple(out, TOK_LPAREN, line, "(");
            break;
        case ')':
            if (paren_depth > 0) paren_depth--;
            emit_simple(out, TOK_RPAREN, line, ")");
            break;
        case '[':
            paren_depth++;
            emit_simple(out, TOK_LBRACKET, line, "[");
            break;
        case ']':
            if (paren_depth > 0) paren_depth--;
            emit_simple(out, TOK_RBRACKET, line, "]");
            break;
        default:
            error_report(PHASE_LEXICAL, line, "invalid character '%c'", *p);
            break;
        }
        p++;
    }

    if (line_has_tokens) {
        emit_simple(out, TOK_NEWLINE, line, "<NEWLINE>");
    }
    while (indent_top > 0) {
        indent_top--;
        emit_simple(out, TOK_DEDENT, line, "<DEDENT>");
    }
    emit_simple(out, TOK_EOF, line, "<EOF>");
}

void token_list_free(TokenList *list)
{
    int i;
    for (i = 0; i < list->count; i++)
        free(list->items[i].lexeme);
    free(list->items);
    list->items = NULL;
    list->count = list->cap = 0;
}

const char *token_kind_name(TokenKind kind)
{
    switch (kind) {
    case TOK_EOF:      return "end of file";
    case TOK_NEWLINE:  return "newline";
    case TOK_INDENT:   return "indent";
    case TOK_DEDENT:   return "dedent";
    case TOK_ID:       return "identifier";
    case TOK_INT_LIT:  return "integer";
    case TOK_FLOAT_LIT:return "float";
    case TOK_BOOL_LIT: return "boolean";
    case TOK_STR_LIT:  return "string";
    case TOK_LET:      return "'let'";
    case TOK_FN:       return "'fn'";
    case TOK_STRUCT:   return "'struct'";
    case TOK_RETURN:   return "'return'";
    case TOK_IF:       return "'if'";
    case TOK_ELIF:     return "'elif'";
    case TOK_ELSE:     return "'else'";
    case TOK_WHILE:    return "'while'";
    case TOK_FOR:      return "'for'";
    case TOK_IN:       return "'in'";
    case TOK_BREAK:    return "'break'";
    case TOK_CONTINUE: return "'continue'";
    case TOK_INT:      return "'int'";
    case TOK_FLOAT:    return "'float'";
    case TOK_BOOL:     return "'bool'";
    case TOK_STR:      return "'str'";
    case TOK_VOID:     return "'void'";
    case TOK_AND:      return "'and'";
    case TOK_OR:       return "'or'";
    case TOK_NOT:      return "'not'";
    case TOK_PLUS:     return "'+'";
    case TOK_MINUS:    return "'-'";
    case TOK_STAR:     return "'*'";
    case TOK_SLASH:    return "'/'";
    case TOK_PERCENT:  return "'%'";
    case TOK_EQ:       return "'=='";
    case TOK_NE:       return "'!='";
    case TOK_LT:       return "'<'";
    case TOK_GT:       return "'>'";
    case TOK_LE:       return "'<='";
    case TOK_GE:       return "'>='";
    case TOK_ANDAND:   return "'&&'";
    case TOK_OROR:     return "'||'";
    case TOK_BANG:     return "'!'";
    case TOK_ASSIGN:   return "'='";
    case TOK_ARROW:    return "'->'";
    case TOK_DOTDOT:   return "'..'";
    case TOK_LPAREN:   return "'('";
    case TOK_RPAREN:   return "')'";
    case TOK_LBRACKET: return "'['";
    case TOK_RBRACKET: return "']'";
    case TOK_COLON:    return "':'";
    case TOK_COMMA:    return "','";
    case TOK_DOT:      return "'.'";
    }
    return "token";
}
