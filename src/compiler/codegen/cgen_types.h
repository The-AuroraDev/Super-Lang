#ifndef SUPER_CGEN_TYPES_H
#define SUPER_CGEN_TYPES_H

#include "compiler/arena/arena.h"
#include "compiler/ast/ast.h"

void cgen_type(Arena *arena, AstNode *type);

#endif