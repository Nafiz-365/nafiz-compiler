/*
 * ast.h - Abstract Syntax Tree (AST) for Nafiz-365.
 */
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
    NODE_FOR,
    NODE_BREAK,
    NODE_CONTINUE,
    NODE_RETURN,
    NODE_FN_DECL,
    NODE_STRUCT_DECL,

    /* Expressions */
    NODE_INT_LIT,
    NODE_FLOAT_LIT,
    NODE_BOOL_LIT,
    NODE_STR_LIT,
    NODE_ARRAY_LIT,
    NODE_VAR_REF,
    NODE_BINOP,
    NODE_UNOP,
    NODE_CALL,
    NODE_INDEX,
    NODE_FIELD,
    NODE_RANGE
} NodeKind;

typedef struct {
    char *name;
    Type *type;
} FieldParam;

typedef struct Node {
    NodeKind kind;
    int line;
    Type *inferred_type;  /* populated by semantic analyzer */

    /* Identifiers / strings / names */
    char *name;
    char *str_val;

    /* Literals */
    long   int_val;
    double float_val;
    bool   bool_val;

    /* VarDecl */
    Type *decl_type;      /* NULL if type-inferred */
    struct Node *init;

    /* Assign / ExprStmt / Return */
    struct Node *target;  /* Assign lvalue (VarRef, Index, Field) */
    struct Node *value;   /* Assign RHS, ExprStmt expr, or Return expr */

    /* If / While / For */
    struct Node *cond;
    struct Node *then_b;
    struct Node *else_b;
    struct Node *body;
    struct Node *iter;    /* For iterable */

    /* Program / Block statements, Array items, Call args */
    struct Node **items;
    int item_count;
    int item_cap;

    /* FnDecl / StructDecl */
    FieldParam *params;
    int param_count;
    int param_cap;
    Type *ret_type;

    /* BinOp / UnOp / Index / Field / Range */
    OpKind op;
    struct Node *left;
    struct Node *right;
} Node;

Node *ast_new(NodeKind kind, int line);
void  ast_push_item(Node *parent, Node *child);
void  ast_push_param(Node *decl, const char *name, Type *type);

Node *ast_var_decl(const char *name, Type *decl_type, Node *init, int line);
Node *ast_assign(Node *target, Node *value, int line);
Node *ast_expr_stmt(Node *expr, int line);
Node *ast_if(Node *cond, Node *then_b, Node *else_b, int line);
Node *ast_while(Node *cond, Node *body, int line);
Node *ast_for(const char *var_name, Node *iter, Node *body, int line);
Node *ast_return(Node *value, int line);
Node *ast_fn_decl(const char *name, Type *ret_type, Node *body, int line);
Node *ast_struct_decl(const char *name, int line);

Node *ast_int_lit(long v, int line);
Node *ast_float_lit(double v, int line);
Node *ast_bool_lit(bool v, int line);
Node *ast_str_lit(const char *s, int line);
Node *ast_array_lit(int line);
Node *ast_var_ref(const char *name, int line);
Node *ast_binop(OpKind op, Node *left, Node *right, int line);
Node *ast_unop(OpKind op, Node *operand, int line);
Node *ast_call(const char *name, int line);
Node *ast_index(Node *target, Node *index, int line);
Node *ast_field(Node *target, const char *field_name, int line);
Node *ast_range(Node *start, Node *end, int line);

const char *op_to_string(OpKind op);
void ast_format_tree(Node *root, StrBuf *sb);
void ast_print_tree(Node *root);
void ast_free(Node *root);

#endif /* AST_H */
