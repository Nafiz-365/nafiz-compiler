/*
 * ast.h - Abstract Syntax Tree (AST) definitions for the Nafiz mini-language.
 *
 * Every construct of the language becomes a Node.  A Node is a single flat
 * struct tagged with a `kind`; fields that do not belong to that kind are
 * simply unused.  This "one struct, many kinds" design keeps the parser
 * actions trivial and is easy to explain: the parser only constructs nodes,
 * the printer only walks them.
 */
#ifndef AST_H
#define AST_H

#include <stdbool.h>

#include "common/common.h"   /* StrBuf for ast_format_tree() */

/* ------------------------------------------------------------------ */
/* Semantic types of the language.                                     */
/* TYPE_ERROR is used by the semantic analyzer to cascade errors       */
/* without printing a second, follow-up message.                       */
/* ------------------------------------------------------------------ */
typedef enum {
    TYPE_INT,
    TYPE_FLOAT,
    TYPE_BOOL,
    TYPE_ERROR
} Type;

/* ------------------------------------------------------------------ */
/* All operators of the language (binary and unary).                   */
/* ------------------------------------------------------------------ */
typedef enum {
    /* arithmetic */
    OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
    /* relational */
    OP_LT, OP_GT, OP_LE, OP_GE, OP_EQ, OP_NE,
    /* logical */
    OP_AND, OP_OR, OP_NOT,
    /* unary minus */
    OP_NEG
} OpKind;

/* ------------------------------------------------------------------ */
/* Node kinds.                                                         */
/* ------------------------------------------------------------------ */
typedef enum {
    NODE_PROGRAM,   /* root: statement list                       */
    NODE_VAR_DECL,  /* int x = e;  /  int x;                      */
    NODE_ASSIGN,    /* x = e;                                    */
    NODE_IF,        /* if (c) s [else s]                          */
    NODE_WHILE,     /* while (c) s                                */
    NODE_PRINT,     /* print e;                                   */
    NODE_BLOCK,     /* { stmts }  (also used as stmt-list shell)  */
    NODE_BINOP,     /* l op r                                     */
    NODE_UNOP,      /* op operand                                 */
    NODE_VAR_REF,   /* identifier used as a value                 */
    NODE_INT_LIT,
    NODE_FLOAT_LIT,
    NODE_BOOL_LIT
} NodeKind;

/* ------------------------------------------------------------------ */
/* The node.  Field groups are commented per kind.                     */
/* ------------------------------------------------------------------ */
typedef struct Node {
    NodeKind kind;
    int line;                 /* source line of the construct (from @n) */

    /* VAR_DECL / ASSIGN / VAR_REF: shared name (heap, owned by node) */
    char *name;

    /* VAR_DECL */
    Type type;                /* declared type                        */
    struct Node *init;        /* initializer expression or NULL       */

    /* ASSIGN (right-hand side) and PRINT (printed expression) */
    struct Node *value;

    /* IF / WHILE */
    struct Node *cond;
    struct Node *then_b;      /* IF: "then" branch                    */
    struct Node *else_b;      /* IF: "else" branch or NULL            */
    struct Node *body;        /* WHILE: loop body                     */

    /* PROGRAM / BLOCK: dynamic statement array                      */
    struct Node **stmts;
    int stmt_count;
    int stmt_cap;

    /* BINOP; for UNOP, `left` is the operand                        */
    OpKind op;
    struct Node *left;
    struct Node *right;

    /* literals */
    long   int_val;
    double float_val;
    bool   bool_val;
} Node;

/* ---------------- constructors (all take ownership of `name`) ------- */
Node *ast_new(NodeKind kind, int line);               /* generic node   */
void  ast_add_stmt(Node *list, Node *stmt);           /* append to list */
Node *ast_list_to_node(Node *list, NodeKind kind, int line); /* steal children */

Node *ast_var_decl(Type type, char *name, Node *init, int line);
Node *ast_assign(char *name, Node *value, int line);
Node *ast_if(Node *cond, Node *then_b, Node *else_b, int line);
Node *ast_while(Node *cond, Node *body, int line);
Node *ast_print(Node *expr, int line);
Node *ast_binop(OpKind op, Node *left, Node *right, int line);
Node *ast_unop(OpKind op, Node *operand, int line);
Node *ast_var_ref(char *name, int line);
Node *ast_int_lit(long v, int line);
Node *ast_float_lit(double v, int line);
Node *ast_bool_lit(bool v, int line);

/* ---------------- utilities ---------------------------------------- */
void ast_print_tree(Node *root);   /* indented tree dump to stdout    */
void ast_format_tree(Node *root, StrBuf *sb); /* same text into a buffer */
void ast_free(Node *root);         /* recursive deallocation          */
char *xstrdup(const char *s);      /* portable strdup (malloc'ed)     */
const char *type_to_string(Type t);
const char *op_to_string(OpKind op);

#endif /* AST_H */
