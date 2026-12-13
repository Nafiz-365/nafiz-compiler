#ifndef AST_H
#define AST_H

#include <stdbool.h>
#include "common.h"

typedef enum {
    OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD,
    OP_LT, OP_GT, OP_LE, OP_GE, OP_EQ, OP_NE,
    OP_AND, OP_OR,
    OP_NOT, OP_NEG
} OpKind;

typedef enum {
    NODE_PROGRAM,
    NODE_BLOCK,
    NODE_VAR_DECL,
    NODE_ASSIGN,
    NODE_EXPR_STMT,
    NODE_IF,
    NODE_WHILE,
    NODE_INT_LIT,
    NODE_FLOAT_LIT,
    NODE_BOOL_LIT,
    NODE_VAR_REF,
    NODE_BINOP,
    NODE_UNOP,
    NODE_CALL
} NodeKind;

typedef struct Node {
    NodeKind kind;
    int line;
    Type *inferred_type;
    char *name;
    long int_val;
    double float_val;
    bool bool_val;
    Type *decl_type;
    struct Node *init;
    struct Node *target;
    struct Node *value;
    struct Node *cond;
    struct Node *then_b;
    struct Node *else_b;
    struct Node *body;
    struct Node **items;
    int item_count;
    int item_cap;
    OpKind op;
    struct Node *left;
    struct Node *right;
} Node;

Node *ast_new(NodeKind kind, int line);
void ast_push_item(Node *parent, Node *child);
Node *ast_var_decl(const char *name, Type *decl_type, Node *init, int line);
Node *ast_assign(Node *target, Node *value, int line);
Node *ast_expr_stmt(Node *expr, int line);
Node *ast_if(Node *cond, Node *then_b, Node *else_b, int line);
Node *ast_while(Node *cond, Node *body, int line);
Node *ast_int_lit(long v, int line);
Node *ast_float_lit(double v, int line);
Node *ast_bool_lit(bool v, int line);
Node *ast_var_ref(const char *name, int line);
Node *ast_binop(OpKind op, Node *left, Node *right, int line);
Node *ast_unop(OpKind op, Node *operand, int line);
Node *ast_call(const char *name, int line);
const char *op_to_string(OpKind op);
void ast_format_tree(Node *root, StrBuf *sb);
void ast_free(Node *root);

#endif
