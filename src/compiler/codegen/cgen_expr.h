#ifndef SUPER_CGEN_EXPR_H
#define SUPER_CGEN_EXPR_H

#include "compiler/arena/arena.h"
#include "compiler/ast/ast.h"

void cgen_expr(Arena *arena, AstNode *expr);

#endif