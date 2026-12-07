/*
 * parser.c - Recursive-Descent statement parser + Pratt expression parser
 *            for Nafiz-365 (Python-style indentation, static types + inference,
 *            functions, structs, arrays, for/while/if/elif/else).
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "parser/parser.h"
#include "common.h"

typedef struct {
    const TokenList *tokens;
    int pos;
    bool panic_mode;
} Parser;

static const Token *peek(Parser *p)
{
    if (p->pos >= p->tokens->count)
        return &p->tokens->items[p->tokens->count - 1];
    return &p->tokens->items[p->pos];
}

static const Token *advance(Parser *p)
{
    const Token *t = peek(p);
    if (t->kind != TOK_EOF)
        p->pos++;
    return t;
}

static bool check(Parser *p, TokenKind kind)
{
    return peek(p)->kind == kind;
}

static bool match(Parser *p, TokenKind kind)
{
    if (check(p, kind)) {
        advance(p);
        return true;
    }
    return false;
}

static void syntax_err(Parser *p, int line, const char *fmt, ...)
{
    char buf[512];
    va_list ap;
    if (p->panic_mode)
        return;
    p->panic_mode = true;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    error_report(PHASE_SYNTAX, line, "%s", buf);
}

static bool expect(Parser *p, TokenKind kind, const char *ctx)
{
    if (check(p, kind)) {
        advance(p);
        return true;
    }
    syntax_err(p, peek(p)->line, "expected %s %s, got %s",
               token_kind_name(kind), ctx ? ctx : "",
               token_kind_name(peek(p)->kind));
    return false;
}

static void synchronize_line(Parser *p)
{
    p->panic_mode = false;
    while (!check(p, TOK_EOF) && !check(p, TOK_NEWLINE) && !check(p, TOK_DEDENT))
        advance(p);
    if (check(p, TOK_NEWLINE))
        advance(p);
}

static void skip_newlines(Parser *p)
{
    while (match(p, TOK_NEWLINE)) {}
}

/* ------------------------------------------------------------------ */
/* Types: int | float | bool | str | void | StructName | T[]           */
/* ------------------------------------------------------------------ */
static Type *parse_type(Parser *p)
{
    Type *t = NULL;
    const Token *tok = peek(p);

    if (match(p, TOK_INT))        t = type_prim(TY_INT);
    else if (match(p, TOK_FLOAT)) t = type_prim(TY_FLOAT);
    else if (match(p, TOK_BOOL))  t = type_prim(TY_BOOL);
    else if (match(p, TOK_STR))   t = type_prim(TY_STR);
    else if (match(p, TOK_VOID))  t = type_prim(TY_VOID);
    else if (match(p, TOK_ID))    t = type_struct(tok->lexeme);
    else {
        syntax_err(p, tok->line, "expected type name, got %s",
                   token_kind_name(tok->kind));
        return type_prim(TY_ERROR);
    }

    while (match(p, TOK_LBRACKET)) {
        expect(p, TOK_RBRACKET, "after '[' in array type");
        t = type_array(t);
    }
    return t;
}

/* ------------------------------------------------------------------ */
/* Pratt Expression Parser                                             */
/* ------------------------------------------------------------------ */
static Node *parse_expr_prec(Parser *p, int min_prec);

static Node *parse_expr(Parser *p)
{
    return parse_expr_prec(p, 1);
}

static int get_infix_prec(TokenKind k)
{
    switch (k) {
    case TOK_OR:
    case TOK_OROR:     return 1;
    case TOK_AND:
    case TOK_ANDAND:   return 2;
    case TOK_EQ:
    case TOK_NE:       return 3;
    case TOK_LT:
    case TOK_GT:
    case TOK_LE:
    case TOK_GE:       return 4;
    case TOK_DOTDOT:   return 5;
    case TOK_PLUS:
    case TOK_MINUS:    return 6;
    case TOK_STAR:
    case TOK_SLASH:
    case TOK_PERCENT:  return 7;
    default:           return 0;
    }
}

static OpKind token_to_binop(TokenKind k)
{
    switch (k) {
    case TOK_PLUS:    return OP_ADD;
    case TOK_MINUS:   return OP_SUB;
    case TOK_STAR:    return OP_MUL;
    case TOK_SLASH:   return OP_DIV;
    case TOK_PERCENT: return OP_MOD;
    case TOK_LT:      return OP_LT;
    case TOK_GT:      return OP_GT;
    case TOK_LE:      return OP_LE;
    case TOK_GE:      return OP_GE;
    case TOK_EQ:      return OP_EQ;
    case TOK_NE:      return OP_NE;
    case TOK_AND:
    case TOK_ANDAND:  return OP_AND;
    case TOK_OR:
    case TOK_OROR:    return OP_OR;
    default:          return OP_ADD;
    }
}

static Node *parse_primary(Parser *p)
{
    const Token *tok = peek(p);

    if (match(p, TOK_INT_LIT))
        return ast_int_lit(tok->int_val, tok->line);
    if (match(p, TOK_FLOAT_LIT))
        return ast_float_lit(tok->float_val, tok->line);
    if (match(p, TOK_BOOL_LIT))
        return ast_bool_lit(tok->bool_val, tok->line);
    if (match(p, TOK_STR_LIT))
        return ast_str_lit(tok->lexeme, tok->line);

    if (match(p, TOK_ID))
        return ast_var_ref(tok->lexeme, tok->line);

    if (match(p, TOK_LPAREN)) {
        Node *inner = parse_expr(p);
        expect(p, TOK_RPAREN, "after parenthesized expression");
        return inner;
    }

    if (match(p, TOK_LBRACKET)) {
        Node *arr = ast_array_lit(tok->line);
        if (!check(p, TOK_RBRACKET)) {
            do {
                ast_push_item(arr, parse_expr(p));
            } while (match(p, TOK_COMMA));
        }
        expect(p, TOK_RBRACKET, "to close array literal");
        return arr;
    }

    if (match(p, TOK_MINUS)) {
        Node *operand = parse_expr_prec(p, 8);
        return ast_unop(OP_NEG, operand, tok->line);
    }

    if (match(p, TOK_NOT) || match(p, TOK_BANG)) {
        Node *operand = parse_expr_prec(p, 8);
        return ast_unop(OP_NOT, operand, tok->line);
    }

    syntax_err(p, tok->line, "unexpected %s in expression",
               token_kind_name(tok->kind));
    return NULL;
}

static Node *parse_postfix(Parser *p)
{
    Node *left = parse_primary(p);
    if (!left)
        return NULL;

    for (;;) {
        if (match(p, TOK_LPAREN)) {
            if (left->kind != NODE_VAR_REF) {
                syntax_err(p, left->line, "only named functions/structs can be called");
                return left;
            }
            Node *call = ast_call(left->name, left->line);
            ast_free(left);
            if (!check(p, TOK_RPAREN)) {
                do {
                    ast_push_item(call, parse_expr(p));
                } while (match(p, TOK_COMMA));
            }
            expect(p, TOK_RPAREN, "after function arguments");
            left = call;
        } else if (match(p, TOK_LBRACKET)) {
            int line = peek(p)->line;
            Node *idx = parse_expr(p);
            expect(p, TOK_RBRACKET, "after index expression");
            left = ast_index(left, idx, line);
        } else if (match(p, TOK_DOT)) {
            const Token *fld = peek(p);
            if (!expect(p, TOK_ID, "after '.'"))
                return left;
            left = ast_field(left, fld->lexeme, fld->line);
        } else {
            break;
        }
    }
    return left;
}

static Node *parse_expr_prec(Parser *p, int min_prec)
{
    Node *left = parse_postfix(p);
    if (!left)
        return NULL;

    for (;;) {
        const Token *op = peek(p);
        int prec = get_infix_prec(op->kind);
        if (prec < min_prec)
            break;
        advance(p);
        Node *right = parse_expr_prec(p, prec + 1);
        if (op->kind == TOK_DOTDOT)
            left = ast_range(left, right, op->line);
        else
            left = ast_binop(token_to_binop(op->kind), left, right, op->line);
    }
    return left;
}

/* ------------------------------------------------------------------ */
/* Statements & Blocks                                                 */
/* ------------------------------------------------------------------ */
static Node *parse_stmt(Parser *p);

static Node *parse_block(Parser *p, int line)
{
    Node *blk = ast_new(NODE_BLOCK, line);
    expect(p, TOK_COLON, "before indented block");
    expect(p, TOK_NEWLINE, "after ':'");
    expect(p, TOK_INDENT, "for indented block");

    while (!check(p, TOK_DEDENT) && !check(p, TOK_EOF)) {
        skip_newlines(p);
        if (check(p, TOK_DEDENT) || check(p, TOK_EOF))
            break;
        Node *st = parse_stmt(p);
        if (st)
            ast_push_item(blk, st);
        if (p->panic_mode)
            synchronize_line(p);
    }
    expect(p, TOK_DEDENT, "at end of block");
    return blk;
}

static Node *parse_if_chain(Parser *p, int line)
{
    Node *cond = parse_expr(p);
    Node *then_b = parse_block(p, line);
    Node *else_b = NULL;

    skip_newlines(p);
    if (check(p, TOK_ELIF)) {
        const Token *et = advance(p);
        else_b = parse_if_chain(p, et->line);
    } else if (match(p, TOK_ELSE)) {
        else_b = parse_block(p, peek(p)->line);
    }
    return ast_if(cond, then_b, else_b, line);
}

static Node *parse_stmt(Parser *p)
{
    const Token *tok = peek(p);

    if (match(p, TOK_LET)) {
        const Token *id = peek(p);
        Type *decl_type = NULL;
        Node *init = NULL;
        if (!expect(p, TOK_ID, "after 'let'"))
            return NULL;
        if (match(p, TOK_COLON))
            decl_type = parse_type(p);
        expect(p, TOK_ASSIGN, "in 'let' declaration");
        init = parse_expr(p);
        if (!check(p, TOK_EOF) && !check(p, TOK_DEDENT))
            expect(p, TOK_NEWLINE, "after variable declaration");
        return ast_var_decl(id->lexeme, decl_type, init, tok->line);
    }

    if (match(p, TOK_FN)) {
        const Token *id = peek(p);
        Type *ret_type = type_prim(TY_VOID);
        Node *fn;
        if (!expect(p, TOK_ID, "after 'fn'"))
            return NULL;
        fn = ast_fn_decl(id->lexeme, ret_type, NULL, tok->line);
        expect(p, TOK_LPAREN, "after function name");
        if (!check(p, TOK_RPAREN)) {
            do {
                const Token *pname = peek(p);
                Type *ptype;
                if (!expect(p, TOK_ID, "for parameter name"))
                    break;
                expect(p, TOK_COLON, "before parameter type");
                ptype = parse_type(p);
                ast_push_param(fn, pname->lexeme, ptype);
            } while (match(p, TOK_COMMA));
        }
        expect(p, TOK_RPAREN, "after parameters");
        if (match(p, TOK_ARROW))
            fn->ret_type = parse_type(p);
        fn->body = parse_block(p, tok->line);
        return fn;
    }

    if (match(p, TOK_STRUCT)) {
        const Token *id = peek(p);
        Node *st;
        if (!expect(p, TOK_ID, "after 'struct'"))
            return NULL;
        st = ast_struct_decl(id->lexeme, tok->line);
        expect(p, TOK_COLON, "after struct name");
        expect(p, TOK_NEWLINE, "after ':'");
        expect(p, TOK_INDENT, "for struct fields");
        while (!check(p, TOK_DEDENT) && !check(p, TOK_EOF)) {
            const Token *fname;
            Type *ftype;
            skip_newlines(p);
            if (check(p, TOK_DEDENT) || check(p, TOK_EOF))
                break;
            fname = peek(p);
            if (!expect(p, TOK_ID, "for struct field name")) {
                synchronize_line(p);
                continue;
            }
            expect(p, TOK_COLON, "before field type");
            ftype = parse_type(p);
            ast_push_param(st, fname->lexeme, ftype);
            if (!check(p, TOK_EOF) && !check(p, TOK_DEDENT))
                expect(p, TOK_NEWLINE, "after struct field");
        }
        expect(p, TOK_DEDENT, "at end of struct declaration");
        return st;
    }

    if (match(p, TOK_IF)) {
        return parse_if_chain(p, tok->line);
    }

    if (match(p, TOK_WHILE)) {
        Node *cond = parse_expr(p);
        Node *body = parse_block(p, tok->line);
        return ast_while(cond, body, tok->line);
    }

    if (match(p, TOK_FOR)) {
        const Token *var = peek(p);
        Node *iter, *body;
        if (!expect(p, TOK_ID, "after 'for'"))
            return NULL;
        expect(p, TOK_IN, "after loop variable");
        iter = parse_expr(p);
        body = parse_block(p, tok->line);
        return ast_for(var->lexeme, iter, body, tok->line);
    }

    if (match(p, TOK_BREAK)) {
        if (!check(p, TOK_EOF) && !check(p, TOK_DEDENT))
            expect(p, TOK_NEWLINE, "after 'break'");
        return ast_new(NODE_BREAK, tok->line);
    }

    if (match(p, TOK_CONTINUE)) {
        if (!check(p, TOK_EOF) && !check(p, TOK_DEDENT))
            expect(p, TOK_NEWLINE, "after 'continue'");
        return ast_new(NODE_CONTINUE, tok->line);
    }

    if (match(p, TOK_RETURN)) {
        Node *val = NULL;
        if (!check(p, TOK_NEWLINE) && !check(p, TOK_EOF) && !check(p, TOK_DEDENT))
            val = parse_expr(p);
        if (!check(p, TOK_EOF) && !check(p, TOK_DEDENT))
            expect(p, TOK_NEWLINE, "after 'return'");
        return ast_return(val, tok->line);
    }

    /* Assignment or expression statement */
    {
        Node *expr = parse_expr(p);
        if (!expr) {
            synchronize_line(p);
            return NULL;
        }
        if (match(p, TOK_ASSIGN)) {
            Node *rhs = parse_expr(p);
            if (!check(p, TOK_EOF) && !check(p, TOK_DEDENT))
                expect(p, TOK_NEWLINE, "after assignment");
            if (expr->kind != NODE_VAR_REF &&
                expr->kind != NODE_INDEX &&
                expr->kind != NODE_FIELD) {
                syntax_err(p, expr->line, "invalid assignment target");
            }
            return ast_assign(expr, rhs, expr->line);
        }
        if (!check(p, TOK_EOF) && !check(p, TOK_DEDENT))
            expect(p, TOK_NEWLINE, "after statement");
        return ast_expr_stmt(expr, expr->line);
    }
}

Node *parse_tokens(const TokenList *tokens)
{
    Parser p;
    Node *prog = ast_new(NODE_PROGRAM, 1);

    p.tokens = tokens;
    p.pos = 0;
    p.panic_mode = false;

    skip_newlines(&p);
    while (!check(&p, TOK_EOF)) {
        Node *st = parse_stmt(&p);
        if (st)
            ast_push_item(prog, st);
        if (p.panic_mode)
            synchronize_line(&p);
        skip_newlines(&p);
    }

    if (prog->item_count == 0 && error_count(PHASE_SYNTAX) == 0 &&
        error_count(PHASE_LEXICAL) == 0) {
        syntax_err(&p, 1, "program is empty");
    }

    return prog;
}
