#ifndef SUPER_OWNERSHIP_H
#define SUPER_OWNERSHIP_H

#include "compiler/arena/arena.h"
#include "compiler/ast/ast.h"

bool ownership_analyze(Arena *arena, AstNode *file);

#endif