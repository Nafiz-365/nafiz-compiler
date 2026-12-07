/*
 * tac.c - Three Address Code (TAC) generator.
 *
 * Structure:
 *   gen_expr(Node *)  -> returns the *address* of the value as a string
 *                        (a variable name, a literal, or a fresh temp
 *                        "tN") and emits the TAC needed to compute it.
 *   gen_stmt(Node *)  -> emits TAC for a statement; control flow uses
 *                        labels "LN" with  ifFalse a goto Lx  /  goto Lx.
 *   tac_generate()    -> resets counters and walks the program.
 *
 * Note on short-circuiting: expressions in this language contain no
 * side effects (there are no ++, no function calls, assignments are
 * statements), so `&&`/`||` are evaluated eagerly - the generated code
 * is observationally equivalent to a short-circuiting one.
 *
 * Note on declarations without an initializer: they emit nothing, the
 * variable simply starts undefined, exactly as the source says.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

#include "tac.h"
#include "ast/ast.h"
#include "common/common.h"

static int temp_count;   /* generates t1, t2, ...      */
static int label_count;  /* generates L1, L2, ...      */

/* Every emitted instruction lands here; the driver decides how to
 * present the list (stdout in human mode, JSON array with --json). */
static StrList tac_lines;

int tac_line_count(void)
{
    return tac_lines.count;
}

const char *tac_line_at(int idx)
{
    return (idx >= 0 && idx < tac_lines.count) ? tac_lines.items[idx] : "";
}

/* ------------------------------------------------------------------ */
/* Emission helpers                                                    */
/* ------------------------------------------------------------------ */

static void tac_emit(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    sl_push(&tac_lines, buf);
}

/* Allocate a formatted string (caller frees it). */
static char *make_str(const char *fmt, ...)
{
    char buf[64];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return xstrdup(buf);     /* portable, defined in ast.c */
}

static char *new_temp(void)
{
    return make_str("t%d", ++temp_count);
}

static int new_label(void)
{
    return ++label_count;
}

/* ------------------------------------------------------------------ */
/* Expressions                                                         */
/* ------------------------------------------------------------------ */

/* Return the address (string) holding the value of `n`. */
static char *gen_expr(Node *n)
{
    char *l, *r, *t;

    switch (n->kind) {

    case NODE_INT_LIT:
        return make_str("%ld", n->int_val);

    case NODE_FLOAT_LIT:
        return make_str("%g", n->float_val);

    case NODE_BOOL_LIT:
        return make_str("%s", n->bool_val ? "true" : "false");

    case NODE_VAR_REF:
        return make_str("%s", n->name);

    case NODE_UNOP: {
        /* t1 = -t2   /   t1 = !t2 */
        l = gen_expr(n->left);                 /* operand */
        t = new_temp();
        tac_emit("%s = %s%s", t, op_to_string(n->op), l);
        free(l);
        return t;                               /* t is heap-allocated */
    }

    case NODE_BINOP: {
        OpKind op = n->op;
        l = gen_expr(n->left);
        r = gen_expr(n->right);
        t = new_temp();
        tac_emit("%s = %s %s %s", t, l, op_to_string(op), r);
        free(l);
        free(r);
        return t;                               /* t is heap-allocated */
    }

    default:
        fprintf(stderr, "fatal: unexpected expression node\n");
        exit(1);
    }
}

/* ------------------------------------------------------------------ */
/* Statements                                                          */
/* ------------------------------------------------------------------ */

static void gen_stmt(Node *n)
{
    int i;
    char *v;

    if (!n)
        return;

    switch (n->kind) {

    case NODE_VAR_DECL:
        if (n->init) {                       /* `x = expr;`  */
            v = gen_expr(n->init);
            tac_emit("%s = %s", n->name, v);
            free(v);
        }
        break;

    case NODE_ASSIGN:
        v = gen_expr(n->value);
        tac_emit("%s = %s", n->name, v);
        free(v);
        break;

    case NODE_PRINT:
        v = gen_expr(n->value);
        tac_emit("print %s", v);
        free(v);
        break;

    case NODE_IF: {
        char *c = gen_expr(n->cond);
        if (n->else_b) {
            /* ifFalse c goto Lelse ; then ; goto Lend ; Lelse: else ; Lend: */
            int l_else = new_label();
            int l_end  = new_label();
            tac_emit("ifFalse %s goto L%d", c, l_else);
            free(c);
            gen_stmt(n->then_b);
            tac_emit("goto L%d", l_end);
            tac_emit("L%d:", l_else);
            gen_stmt(n->else_b);
            tac_emit("L%d:", l_end);
        } else {
            /* ifFalse c goto Lend ; then ; Lend: */
            int l_end = new_label();
            tac_emit("ifFalse %s goto L%d", c, l_end);
            free(c);
            gen_stmt(n->then_b);
            tac_emit("L%d:", l_end);
        }
        break;
    }

    case NODE_WHILE: {
        /* Lcond: ifFalse c goto Lend ; body ; goto Lcond ; Lend: */
        int l_cond = new_label();
        int l_end  = new_label();
        char *c;
        tac_emit("L%d:", l_cond);
        c = gen_expr(n->cond);
        tac_emit("ifFalse %s goto L%d", c, l_end);
        free(c);
        gen_stmt(n->body);
        tac_emit("goto L%d", l_cond);
        tac_emit("L%d:", l_end);
        break;
    }

    case NODE_BLOCK:
    case NODE_PROGRAM:
        for (i = 0; i < n->stmt_count; i++)
            gen_stmt(n->stmts[i]);
        break;

    default:
        fprintf(stderr, "fatal: unexpected statement node\n");
        exit(1);
    }
}

/* ------------------------------------------------------------------ */
/* Entry point                                                         */
/* ------------------------------------------------------------------ */

void tac_generate(Node *root)
{
    /* tac_lines is a static StrList (zero-initialised); reset it so a
     * second run would start empty. */
    sl_reset(&tac_lines);
    temp_count = 0;
    label_count = 0;
    gen_stmt(root);
}
