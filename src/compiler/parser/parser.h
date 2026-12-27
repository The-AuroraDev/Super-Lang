#ifndef SUPER_PARSER_H
#define SUPER_PARSER_H

#include <stdbool.h>
#include "compiler/lexer/lexer.h"
#include "compiler/ast/ast.h"
#include "compiler/arena/arena.h"

typedef struct {
    Lexer *lexer;
    Token current;
    Token previous;
    Token lookahead;
    bool has_lookahead;
    int delimiter_depth;
    Arena *arena;
    bool had_error;
    bool panic_mode;
} Parser;

Parser *parser_new(Arena *arena, Lexer *lexer);
AstNode *parser_parse(Parser *parser);
void parser_free(Parser *parser);

#endif
