/*
 * ast.c - AST constructors, the indented tree printer, and the destructor.
 *
 * Design notes (viva-friendly):
 *  - Every constructor is 3-8 lines: allocate, fill fields, return.
 *  - Statement lists (PROGRAM/BLOCK) grow dynamically (doubling capacity).
 *  - The printer is a single recursive function; indentation = 2 spaces
 *    per depth level, so the output is stable and easy to diff in tests.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

char *xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *p = (char *)malloc(n);
    if (p)
        memcpy(p, s, n);
    return p;
}

Node *ast_new(NodeKind kind, int line)
{
    Node *n = (Node *)calloc(1, sizeof(Node));   /* zero-initialised */
    if (!n) {
        fprintf(stderr, "fatal: out of memory\n");
        exit(1);
    }
    n->kind = kind;
    n->line = line;
    return n;
}

/* Append `stmt` to a list node (PROGRAM or BLOCK shell).  NULL statements
 * produced by parser error recovery are silently ignored. */
void ast_add_stmt(Node *list, Node *stmt)
{
    if (!list || !stmt)
        return;
    if (list->stmt_count == list->stmt_cap) {
        list->stmt_cap = list->stmt_cap ? list->stmt_cap * 2 : 4;
        list->stmts = (Node **)realloc(list->stmts,
                                       sizeof(Node *) * list->stmt_cap);
        if (!list->stmts) {
            fprintf(stderr, "fatal: out of memory\n");
            exit(1);
        }
    }
    list->stmts[list->stmt_count++] = stmt;
}

/*
 * Convert the temporary statement-list shell into a real node of the
 * requested kind (NODE_PROGRAM for the root, NODE_BLOCK for `{ ... }`).
 * The children array is *moved* into the new node; the shell is freed.
 */
Node *ast_list_to_node(Node *list, NodeKind kind, int line)
{
    Node *n = ast_new(kind, line);
    if (list) {
        n->stmts     = list->stmts;
        n->stmt_count = list->stmt_count;
        n->stmt_cap  = list->stmt_cap;
        list->stmts     = NULL;   /* ownership transferred */
        list->stmt_count = 0;
        list->stmt_cap  = 0;
        free(list);
    }
    return n;
}

/* ------------------------------------------------------------------ */
/* Constructors                                                        */
/* ------------------------------------------------------------------ */

Node *ast_var_decl(Type type, char *name, Node *init, int line)
{
    Node *n = ast_new(NODE_VAR_DECL, line);
    n->type = type;
    n->name = name;      /* owned */
    n->init = init;
    return n;
}

Node *ast_assign(char *name, Node *value, int line)
{
    Node *n = ast_new(NODE_ASSIGN, line);
    n->name  = name;     /* owned */
    n->value = value;
    return n;
}

Node *ast_if(Node *cond, Node *then_b, Node *else_b, int line)
{
    Node *n = ast_new(NODE_IF, line);
    n->cond   = cond;
    n->then_b = then_b;
    n->else_b = else_b;  /* NULL when there is no else branch */
    return n;
}

Node *ast_while(Node *cond, Node *body, int line)
{
    Node *n = ast_new(NODE_WHILE, line);
    n->cond = cond;
    n->body = body;
    return n;
}

Node *ast_print(Node *expr, int line)
{
    Node *n = ast_new(NODE_PRINT, line);
    n->value = expr;
    return n;
}

Node *ast_binop(OpKind op, Node *left, Node *right, int line)
{
    Node *n = ast_new(NODE_BINOP, line);
    n->op    = op;
    n->left  = left;
    n->right = right;
    return n;
}

Node *ast_unop(OpKind op, Node *operand, int line)
{
    Node *n = ast_new(NODE_UNOP, line);
    n->op   = op;
    n->left = operand;   /* unary node stores its operand in `left` */
    return n;
}

Node *ast_var_ref(char *name, int line)
{
    Node *n = ast_new(NODE_VAR_REF, line);
    n->name = name;      /* owned */
    return n;
}

Node *ast_int_lit(long v, int line)
{
    Node *n = ast_new(NODE_INT_LIT, line);
    n->int_val = v;
    return n;
}

Node *ast_float_lit(double v, int line)
{
    Node *n = ast_new(NODE_FLOAT_LIT, line);
    n->float_val = v;
    return n;
}

Node *ast_bool_lit(bool v, int line)
{
    Node *n = ast_new(NODE_BOOL_LIT, line);
    n->bool_val = v;
    return n;
}

/* ------------------------------------------------------------------ */
/* String helpers (shared with semantic.c and tac.c)                   */
/* ------------------------------------------------------------------ */

const char *type_to_string(Type t)
{
    switch (t) {
    case TYPE_INT:   return "int";
    case TYPE_FLOAT: return "float";
    case TYPE_BOOL:  return "bool";
    default:         return "<error>";
    }
}

const char *op_to_string(OpKind op)
{
    switch (op) {
    case OP_ADD: return "+";
    case OP_SUB: return "-";
    case OP_MUL: return "*";
    case OP_DIV: return "/";
    case OP_MOD: return "%";
    case OP_LT:  return "<";
    case OP_GT:  return ">";
    case OP_LE:  return "<=";
    case OP_GE:  return ">=";
    case OP_EQ:  return "==";
    case OP_NE:  return "!=";
    case OP_AND: return "&&";
    case OP_OR:  return "||";
    case OP_NOT: return "!";
    case OP_NEG: return "-";
    default:     return "?";
    }
}

/* ------------------------------------------------------------------ */
/* Indented tree printer                                               */
/*                                                                     */
/* The recursive worker appends text to a StrBuf; ast_format_tree()    */
/* exposes that directly (used by --json) and ast_print_tree() wraps   */
/* it for the human-readable CLI output.                               */
/* ------------------------------------------------------------------ */

/* One recursive worker: print the node's label at `depth`, then recurse
 * into whichever children that kind owns. */
static void print_node(Node *n, int depth, StrBuf *sb)
{
    int i;

    if (!n)
        return;

    for (i = 0; i < depth; i++)
        sb_append(sb, "  ");

    switch (n->kind) {
    case NODE_PROGRAM:
        sb_append(sb, "Program\n");
        for (i = 0; i < n->stmt_count; i++)
            print_node(n->stmts[i], depth + 1, sb);
        break;

    case NODE_BLOCK:
        sb_appendf(sb, "Block (line %d)\n", n->line);
        for (i = 0; i < n->stmt_count; i++)
            print_node(n->stmts[i], depth + 1, sb);
        break;

    case NODE_VAR_DECL:
        sb_appendf(sb, "VarDecl %s %s (line %d)\n",
                   type_to_string(n->type), n->name, n->line);
        print_node(n->init, depth + 1, sb);   /* prints nothing when NULL */
        break;

    case NODE_ASSIGN:
        sb_appendf(sb, "Assign %s (line %d)\n", n->name, n->line);
        print_node(n->value, depth + 1, sb);
        break;

    case NODE_IF:
        sb_appendf(sb, "If (line %d)\n", n->line);
        print_node(n->cond,   depth + 1, sb);   /* 1st child: condition */
        print_node(n->then_b, depth + 1, sb);   /* 2nd child: then-part  */
        print_node(n->else_b, depth + 1, sb);   /* 3rd child: else-part  */
        break;

    case NODE_WHILE:
        sb_appendf(sb, "While (line %d)\n", n->line);
        print_node(n->cond, depth + 1, sb);
        print_node(n->body, depth + 1, sb);
        break;

    case NODE_PRINT:
        sb_appendf(sb, "Print (line %d)\n", n->line);
        print_node(n->value, depth + 1, sb);
        break;

    case NODE_BINOP:
        sb_appendf(sb, "BinOp %s\n", op_to_string(n->op));
        print_node(n->left,  depth + 1, sb);
        print_node(n->right, depth + 1, sb);
        break;

    case NODE_UNOP:
        sb_appendf(sb, "UnOp %s\n", op_to_string(n->op));
        print_node(n->left, depth + 1, sb);
        break;

    case NODE_VAR_REF:
        sb_appendf(sb, "VarRef %s\n", n->name);
        break;

    case NODE_INT_LIT:
        sb_appendf(sb, "IntLit %ld\n", n->int_val);
        break;

    case NODE_FLOAT_LIT:
        sb_appendf(sb, "FloatLit %g\n", n->float_val);
        break;

    case NODE_BOOL_LIT:
        sb_appendf(sb, "BoolLit %s\n", n->bool_val ? "true" : "false");
        break;
    }
}

void ast_format_tree(Node *root, StrBuf *sb)
{
    print_node(root, 0, sb);
}

void ast_print_tree(Node *root)
{
    StrBuf sb;
    sb_init(&sb);
    ast_format_tree(root, &sb);
    fputs(sb.data, stdout);
    sb_free(&sb);
}

/* ------------------------------------------------------------------ */
/* Destructor                                                          */
/* ------------------------------------------------------------------ */

void ast_free(Node *n)
{
    int i;

    if (!n)
        return;

    free(n->name);                     /* NULL-safe */
    ast_free(n->init);
    ast_free(n->value);
    ast_free(n->cond);
    ast_free(n->then_b);
    ast_free(n->else_b);
    ast_free(n->body);
    ast_free(n->left);
    ast_free(n->right);
    for (i = 0; i < n->stmt_count; i++)
        ast_free(n->stmts[i]);
    free(n->stmts);
    free(n);
}
