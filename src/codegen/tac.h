#ifndef TAC_H
#define TAC_H

#include "ast/ast.h"

typedef struct {
    StrList disasm;
} TACProgram;

void tac_generate(Node *root, TACProgram *out);
void tac_free(TACProgram *program);

#endif
