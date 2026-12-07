/*
 * tac.h - Three Address Code (TAC) generation.
 */
#ifndef TAC_H
#define TAC_H

#include "ast/ast.h"

/*
 * Emit the Three Address Code of a *validated* program.
 * Must only be called when the compiler has 0 lexical, 0 syntax and
 * 0 semantic errors (the driver enforces this).
 *
 * TAC uses temporaries (t1, t2, ...) and labels (L1, L2, ...) with
 * ifFalse / goto / print as required by the spec.
 *
 * The generated instructions are collected in an internal list; the
 * driver either prints them (human mode) or serialises them into the
 * JSON "tac" array (--json mode).
 */
void tac_generate(Node *root);

/* Access to the collected TAC lines (valid until the next run). */
int tac_line_count(void);
const char *tac_line_at(int idx);

#endif /* TAC_H */
