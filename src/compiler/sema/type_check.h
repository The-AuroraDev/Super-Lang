#ifndef SUPER_TYPE_CHECK_H
#define SUPER_TYPE_CHECK_H

#include "compiler/arena/arena.h"
#include "compiler/ast/ast.h"

bool type_check(Arena *arena, AstNode *file);

#endif