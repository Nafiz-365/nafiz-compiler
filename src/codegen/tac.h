/*
 * tac.h - Three Address Code (TAC) generation.
 */
#ifndef TAC_H
#define TAC_H

#include "ast/ast.h"

/*
 * Emit the Three Address Code of a *validated* program to stdout.
 * Must only be called when the compiler has 0 lexical, 0 syntax and
 * 0 semantic errors (the driver enforces this).
 *
 * TAC uses temporaries (t1, t2, ...) and labels (L1, L2, ...) with
 * ifFalse / goto / print as required by the spec.
 */
void tac_generate(Node *root);

#endif /* TAC_H */
