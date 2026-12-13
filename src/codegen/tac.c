#include <stdio.h>
#include <stdlib.h>

#include "codegen/tac.h"

typedef struct {
    TACProgram *program;
    int temp_count;
    int label_count;
} TACBuilder;

static const char *tac_expression(TACBuilder *builder, Node *node)
{
    static char result[128];
    char left[128];
    char right[128];
    char line[256];

    if (!node) {
        snprintf(result, sizeof(result), "0");
        return result;
    }

    switch (node->kind) {
    case NODE_INT_LIT:
        snprintf(result, sizeof(result), "%ld", node->int_val);
        break;
    case NODE_FLOAT_LIT:
        snprintf(result, sizeof(result), "%g", node->float_val);
        break;
    case NODE_BOOL_LIT:
        snprintf(result, sizeof(result), "%s", node->bool_val ? "true" : "false");
        break;
    case NODE_VAR_REF:
        snprintf(result, sizeof(result), "%s", node->name);
        break;
    case NODE_UNOP: {
        const char *operand = tac_expression(builder, node->left);
        snprintf(left, sizeof(left), "%s", operand);
        snprintf(result, sizeof(result), "t%d", ++builder->temp_count);
        snprintf(line, sizeof(line), "%s = %s%s",
                 result, node->op == OP_NOT ? "!" : "-", left);
        sl_push(&builder->program->disasm, line);
        break;
    }
    case NODE_BINOP: {
        const char *left_value = tac_expression(builder, node->left);
        snprintf(left, sizeof(left), "%s", left_value);
        const char *right_value = tac_expression(builder, node->right);
        snprintf(right, sizeof(right), "%s", right_value);
        snprintf(result, sizeof(result), "t%d", ++builder->temp_count);
        snprintf(line, sizeof(line), "%s = %s %s %s",
                 result, left, op_to_string(node->op), right);
        sl_push(&builder->program->disasm, line);
        break;
    }
    case NODE_CALL:
        snprintf(result, sizeof(result), "print");
        break;
    default:
        snprintf(result, sizeof(result), "0");
        break;
    }

    return result;
}

static void tac_statement(TACBuilder *builder, Node *node);

static void tac_block(TACBuilder *builder, Node *block)
{
    int i;
    if (!block) return;
    for (i = 0; i < block->item_count; i++)
        tac_statement(builder, block->items[i]);
}

static void tac_statement(TACBuilder *builder, Node *node)
{
    char line[256];
    int i;

    if (!node) return;

    switch (node->kind) {
    case NODE_VAR_DECL:
        if (node->init) {
            const char *value = tac_expression(builder, node->init);
            snprintf(line, sizeof(line), "%s = %s", node->name, value);
        } else {
            snprintf(line, sizeof(line), "%s = ?", node->name);
        }
        sl_push(&builder->program->disasm, line);
        break;
    case NODE_ASSIGN: {
        const char *value = tac_expression(builder, node->value);
        snprintf(line, sizeof(line), "%s = %s", node->target->name, value);
        sl_push(&builder->program->disasm, line);
        break;
    }
    case NODE_EXPR_STMT:
        if (node->value && node->value->kind == NODE_CALL) {
            for (i = 0; i < node->value->item_count; i++) {
                const char *value = tac_expression(builder, node->value->items[i]);
                snprintf(line, sizeof(line), "print %s", value);
                sl_push(&builder->program->disasm, line);
            }
        }
        break;
    case NODE_IF: {
        int false_label = ++builder->label_count;
        int end_label = ++builder->label_count;
        const char *condition = tac_expression(builder, node->cond);

        snprintf(line, sizeof(line), "ifFalse %s goto L%d", condition, false_label);
        sl_push(&builder->program->disasm, line);
        tac_block(builder, node->then_b);

        if (node->else_b) {
            snprintf(line, sizeof(line), "goto L%d", end_label);
            sl_push(&builder->program->disasm, line);
        }

        snprintf(line, sizeof(line), "L%d:", false_label);
        sl_push(&builder->program->disasm, line);

        if (node->else_b) {
            tac_block(builder, node->else_b);
            snprintf(line, sizeof(line), "L%d:", end_label);
            sl_push(&builder->program->disasm, line);
        }
        break;
    }
    case NODE_WHILE: {
        int start_label = ++builder->label_count;
        int end_label = ++builder->label_count;

        snprintf(line, sizeof(line), "L%d:", start_label);
        sl_push(&builder->program->disasm, line);
        {
            const char *condition = tac_expression(builder, node->cond);
            snprintf(line, sizeof(line), "ifFalse %s goto L%d", condition, end_label);
            sl_push(&builder->program->disasm, line);
        }
        tac_block(builder, node->body);
        snprintf(line, sizeof(line), "goto L%d", start_label);
        sl_push(&builder->program->disasm, line);
        snprintf(line, sizeof(line), "L%d:", end_label);
        sl_push(&builder->program->disasm, line);
        break;
    }
    default:
        break;
    }
}

void tac_generate(Node *root, TACProgram *out)
{
    TACBuilder builder;
    int i;

    sl_init(&out->disasm);
    builder.program = out;
    builder.temp_count = 0;
    builder.label_count = 0;

    if (!root) return;
    for (i = 0; i < root->item_count; i++)
        tac_statement(&builder, root->items[i]);
}

void tac_free(TACProgram *program)
{
    sl_free(&program->disasm);
}
