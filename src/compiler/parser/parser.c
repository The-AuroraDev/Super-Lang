#include "compiler/parser/parser_internal.h"
#include "compiler/arena/arena.h"

Parser *parser_new(Arena *arena, Lexer *lexer)
{
    Parser *parser = arena_alloc_t(arena, Parser);
    parser->lexer = lexer;
    parser->arena = arena;
    parser->current = lexer_next(lexer);
    parser->previous = (Token){0};
    parser->lookahead = (Token){0};
    parser->has_lookahead = false;
    parser->delimiter_depth = 0;
    parser->had_error = false;
    parser->panic_mode = false;
    return parser;
}

AstNode *parser_parse(Parser *parser)
{
    return parse_file(parser);
}

void parser_free(Parser *parser)
{
    (void)parser;
}
