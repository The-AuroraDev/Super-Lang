#include "compiler/ast/ast.h"
#include "compiler/arena/arena.h"

AstNode *ast_new(Arena *arena, AstKind kind, Token token) {
    AstNode *node = arena_alloc_t(arena, AstNode);
    node->kind = kind;
    node->token = token;
    return node;
}
