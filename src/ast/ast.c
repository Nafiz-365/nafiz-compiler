/*
 * ast.c - AST constructors, indented tree printer, and recursive free.
 */
#include <stdio.h>
#include <stdlib.h>

#include "ast/ast.h"

Node *ast_new(NodeKind kind, int line)
{
    Node *n = (Node *)calloc(1, sizeof(Node));
    if (!n) {
        fprintf(stderr, "fatal: out of memory\n");
        exit(1);
    }
    n->kind = kind;
    n->line = line;
    return n;
}

void ast_push_item(Node *parent, Node *child)
{
    if (!parent || !child)
        return;
    if (parent->item_count == parent->item_cap) {
        parent->item_cap = parent->item_cap ? parent->item_cap * 2 : 4;
        parent->items = (Node **)realloc(parent->items,
                                         sizeof(Node *) * parent->item_cap);
        if (!parent->items) {
            fprintf(stderr, "fatal: out of memory\n");
            exit(1);
        }
    }
    parent->items[parent->item_count++] = child;
}

void ast_push_param(Node *decl, const char *name, Type *type)
{
    if (!decl)
        return;
    if (decl->param_count == decl->param_cap) {
        decl->param_cap = decl->param_cap ? decl->param_cap * 2 : 4;
        decl->params = (FieldParam *)realloc(decl->params,
                                             sizeof(FieldParam) * decl->param_cap);
        if (!decl->params) {
            fprintf(stderr, "fatal: out of memory\n");
            exit(1);
        }
    }
    decl->params[decl->param_count].name = xstrdup(name);
    decl->params[decl->param_count].type = type;
    decl->param_count++;
}

Node *ast_var_decl(const char *name, Type *decl_type, Node *init, int line)
{
    Node *n = ast_new(NODE_VAR_DECL, line);
    n->name = xstrdup(name);
    n->decl_type = decl_type;
    n->init = init;
    return n;
}

Node *ast_assign(Node *target, Node *value, int line)
{
    Node *n = ast_new(NODE_ASSIGN, line);
    n->target = target;
    n->value = value;
    return n;
}

Node *ast_expr_stmt(Node *expr, int line)
{
    Node *n = ast_new(NODE_EXPR_STMT, line);
    n->value = expr;
    return n;
}

Node *ast_if(Node *cond, Node *then_b, Node *else_b, int line)
{
    Node *n = ast_new(NODE_IF, line);
    n->cond = cond;
    n->then_b = then_b;
    n->else_b = else_b;
    return n;
}

Node *ast_while(Node *cond, Node *body, int line)
{
    Node *n = ast_new(NODE_WHILE, line);
    n->cond = cond;
    n->body = body;
    return n;
}

Node *ast_for(const char *var_name, Node *iter, Node *body, int line)
{
    Node *n = ast_new(NODE_FOR, line);
    n->name = xstrdup(var_name);
    n->iter = iter;
    n->body = body;
    return n;
}

Node *ast_return(Node *value, int line)
{
    Node *n = ast_new(NODE_RETURN, line);
    n->value = value;
    return n;
}

Node *ast_fn_decl(const char *name, Type *ret_type, Node *body, int line)
{
    Node *n = ast_new(NODE_FN_DECL, line);
    n->name = xstrdup(name);
    n->ret_type = ret_type;
    n->body = body;
    return n;
}

Node *ast_struct_decl(const char *name, int line)
{
    Node *n = ast_new(NODE_STRUCT_DECL, line);
    n->name = xstrdup(name);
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

Node *ast_str_lit(const char *s, int line)
{
    Node *n = ast_new(NODE_STR_LIT, line);
    n->str_val = xstrdup(s ? s : "");
    return n;
}

Node *ast_array_lit(int line)
{
    return ast_new(NODE_ARRAY_LIT, line);
}

Node *ast_var_ref(const char *name, int line)
{
    Node *n = ast_new(NODE_VAR_REF, line);
    n->name = xstrdup(name);
    return n;
}

Node *ast_binop(OpKind op, Node *left, Node *right, int line)
{
    Node *n = ast_new(NODE_BINOP, line);
    n->op = op;
    n->left = left;
    n->right = right;
    return n;
}

Node *ast_unop(OpKind op, Node *operand, int line)
{
    Node *n = ast_new(NODE_UNOP, line);
    n->op = op;
    n->left = operand;
    return n;
}

Node *ast_call(const char *name, int line)
{
    Node *n = ast_new(NODE_CALL, line);
    n->name = xstrdup(name);
    return n;
}

Node *ast_index(Node *target, Node *index, int line)
{
    Node *n = ast_new(NODE_INDEX, line);
    n->left = target;
    n->right = index;
    return n;
}

Node *ast_field(Node *target, const char *field_name, int line)
{
    Node *n = ast_new(NODE_FIELD, line);
    n->left = target;
    n->name = xstrdup(field_name);
    return n;
}

Node *ast_range(Node *start, Node *end, int line)
{
    Node *n = ast_new(NODE_RANGE, line);
    n->left = start;
    n->right = end;
    return n;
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
    case OP_AND: return "and";
    case OP_OR:  return "or";
    case OP_NOT: return "not";
    case OP_NEG: return "-";
    }
    return "?";
}

static void indent_sb(StrBuf *sb, int depth)
{
    int i;
    for (i = 0; i < depth; i++)
        sb_append(sb, "  ");
}

static void print_node(Node *n, int depth, StrBuf *sb)
{
    int i;
    if (!n)
        return;

    indent_sb(sb, depth);

    switch (n->kind) {
    case NODE_PROGRAM:
        sb_append(sb, "Program\n");
        for (i = 0; i < n->item_count; i++)
            print_node(n->items[i], depth + 1, sb);
        break;
    case NODE_BLOCK:
        sb_appendf(sb, "Block (line %d)\n", n->line);
        for (i = 0; i < n->item_count; i++)
            print_node(n->items[i], depth + 1, sb);
        break;
    case NODE_VAR_DECL:
        sb_appendf(sb, "Let %s : %s (line %d)\n",
                   n->name,
                   n->decl_type ? type_to_string(n->decl_type) : "<inferred>",
                   n->line);
        print_node(n->init, depth + 1, sb);
        break;
    case NODE_ASSIGN:
        sb_appendf(sb, "Assign (line %d)\n", n->line);
        print_node(n->target, depth + 1, sb);
        print_node(n->value, depth + 1, sb);
        break;
    case NODE_EXPR_STMT:
        sb_appendf(sb, "ExprStmt (line %d)\n", n->line);
        print_node(n->value, depth + 1, sb);
        break;
    case NODE_IF:
        sb_appendf(sb, "If (line %d)\n", n->line);
        print_node(n->cond, depth + 1, sb);
        print_node(n->then_b, depth + 1, sb);
        print_node(n->else_b, depth + 1, sb);
        break;
    case NODE_WHILE:
        sb_appendf(sb, "While (line %d)\n", n->line);
        print_node(n->cond, depth + 1, sb);
        print_node(n->body, depth + 1, sb);
        break;
    case NODE_FOR:
        sb_appendf(sb, "For %s (line %d)\n", n->name, n->line);
        print_node(n->iter, depth + 1, sb);
        print_node(n->body, depth + 1, sb);
        break;
    case NODE_BREAK:
        sb_appendf(sb, "Break (line %d)\n", n->line);
        break;
    case NODE_CONTINUE:
        sb_appendf(sb, "Continue (line %d)\n", n->line);
        break;
    case NODE_RETURN:
        sb_appendf(sb, "Return (line %d)\n", n->line);
        print_node(n->value, depth + 1, sb);
        break;
    case NODE_FN_DECL:
        sb_appendf(sb, "Fn %s(", n->name);
        for (i = 0; i < n->param_count; i++) {
            sb_appendf(sb, "%s%s: %s", i ? ", " : "",
                       n->params[i].name, type_to_string(n->params[i].type));
        }
        sb_appendf(sb, ") -> %s (line %d)\n",
                   type_to_string(n->ret_type), n->line);
        print_node(n->body, depth + 1, sb);
        break;
    case NODE_STRUCT_DECL:
        sb_appendf(sb, "Struct %s (line %d)\n", n->name, n->line);
        for (i = 0; i < n->param_count; i++) {
            indent_sb(sb, depth + 1);
            sb_appendf(sb, "Field %s: %s\n",
                       n->params[i].name, type_to_string(n->params[i].type));
        }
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
    case NODE_STR_LIT:
        sb_appendf(sb, "StrLit \"%s\"\n", n->str_val);
        break;
    case NODE_ARRAY_LIT:
        sb_appendf(sb, "ArrayLit [%d]\n", n->item_count);
        for (i = 0; i < n->item_count; i++)
            print_node(n->items[i], depth + 1, sb);
        break;
    case NODE_VAR_REF:
        sb_appendf(sb, "VarRef %s\n", n->name);
        break;
    case NODE_BINOP:
        sb_appendf(sb, "BinOp %s\n", op_to_string(n->op));
        print_node(n->left, depth + 1, sb);
        print_node(n->right, depth + 1, sb);
        break;
    case NODE_UNOP:
        sb_appendf(sb, "UnOp %s\n", op_to_string(n->op));
        print_node(n->left, depth + 1, sb);
        break;
    case NODE_CALL:
        sb_appendf(sb, "Call %s(%d args)\n", n->name, n->item_count);
        for (i = 0; i < n->item_count; i++)
            print_node(n->items[i], depth + 1, sb);
        break;
    case NODE_INDEX:
        sb_append(sb, "Index\n");
        print_node(n->left, depth + 1, sb);
        print_node(n->right, depth + 1, sb);
        break;
    case NODE_FIELD:
        sb_appendf(sb, "Field .%s\n", n->name);
        print_node(n->left, depth + 1, sb);
        break;
    case NODE_RANGE:
        sb_append(sb, "Range ..\n");
        print_node(n->left, depth + 1, sb);
        print_node(n->right, depth + 1, sb);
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

void ast_free(Node *n)
{
    int i;
    if (!n)
        return;
    free(n->name);
    free(n->str_val);
    ast_free(n->init);
    ast_free(n->target);
    ast_free(n->value);
    ast_free(n->cond);
    ast_free(n->then_b);
    ast_free(n->else_b);
    ast_free(n->body);
    ast_free(n->iter);
    ast_free(n->left);
    ast_free(n->right);
    for (i = 0; i < n->item_count; i++)
        ast_free(n->items[i]);
    free(n->items);
    for (i = 0; i < n->param_count; i++)
        free(n->params[i].name);
    free(n->params);
    free(n);
}
