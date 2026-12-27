#ifndef SUPER_CGEN_STMT_H
#define SUPER_CGEN_STMT_H

#include "compiler/arena/arena.h"
#include "compiler/ast/ast.h"

void cgen_stmt(Arena *arena, AstNode *stmt);

#endif