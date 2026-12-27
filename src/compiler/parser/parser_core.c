#include "compiler/parser/parser_internal.h"
#include "compiler/arena/arena.h"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

bool token_equals(Token token, const char *text)
{
    size_t length = strlen(text);
    return token.length == length && memcmp(token.start, text, length) == 0;
}

void parser_error_at(Parser *parser, Token token, const char *message)
{
    if (parser->panic_mode) {
        return;
    }
    parser->panic_mode = true;
    parser->had_error = true;
    fprintf(stderr, "Error[E000] %zu:%zu: %s\n", token.line, token.column, message);
}

void parser_error(Parser *parser, const char *message)
{
    parser_error_at(parser, parser->current, message);
}

static void parser_fill_lookahead(Parser *parser)
{
    if (!parser->has_lookahead) {
        parser->lookahead = lexer_next(parser->lexer);
        parser->has_lookahead = true;
    }
}

Token parser_peek(Parser *parser)
{
    parser_fill_lookahead(parser);
    return parser->lookahead;
}

void parser_advance(Parser *parser)
{
    parser->previous = parser->current;
    if (parser->has_lookahead) {
        parser->current = parser->lookahead;
        parser->has_lookahead = false;
    } else {
        parser->current = lexer_next(parser->lexer);
    }
}

bool parser_check(Parser *parser, TokenKind kind)
{
    return parser->current.kind == kind;
}

bool parser_check_ident(Parser *parser, const char *text)
{
    return parser->current.kind == TOKEN_IDENT && token_equals(parser->current, text);
}

bool parser_peek_is(Parser *parser, TokenKind kind)
{
    return parser_peek(parser).kind == kind;
}

bool parser_peek_ident(Parser *parser, const char *text)
{
    Token token = parser_peek(parser);
    return token.kind == TOKEN_IDENT && token_equals(token, text);
}

bool parser_can_continue_expression(Parser *parser)
{
    return parser->delimiter_depth > 0 || parser->current.line == parser->previous.line;
}

bool parser_match(Parser *parser, TokenKind kind)
{
    if (!parser_check(parser, kind)) {
        return false;
    }
    parser_advance(parser);
    return true;
}

bool parser_expect(Parser *parser, TokenKind kind, const char *message)
{
    if (parser_match(parser, kind)) {
        return true;
    }
    parser_error(parser, message);
    return false;
}

void parser_consume_semicolon(Parser *parser)
{
    parser_match(parser, TOKEN_SEMICOLON);
}

void parser_synchronize_statement(Parser *parser)
{
    parser->panic_mode = false;
    if (parser_match(parser, TOKEN_SEMICOLON)) {
        return;
    }
    if (parser->previous.kind == TOKEN_SEMICOLON) {
        if (!parser_check(parser, TOKEN_EOF) && !parser_check(parser, TOKEN_FN) &&
            !parser_check(parser, TOKEN_STRUCT) && !parser_check(parser, TOKEN_INTERFACE) &&
            !parser_check(parser, TOKEN_TYPE) && !parser_check(parser, TOKEN_INCLUDE) &&
            !parser_check(parser, TOKEN_IF) && !parser_check(parser, TOKEN_FOR) &&
            !parser_check(parser, TOKEN_SWITCH) && !parser_check(parser, TOKEN_RETURN) &&
            !parser_check(parser, TOKEN_BREAK) && !parser_check(parser, TOKEN_CONTINUE) &&
            !parser_check(parser, TOKEN_DOT_KW) && !parser_check(parser, TOKEN_HASH)) {
            parser_advance(parser);
        }
        return;
    }
    while (!parser_check(parser, TOKEN_EOF) && !parser_check(parser, TOKEN_RBRACE)) {
        switch (parser->current.kind) {
        case TOKEN_FN:
        case TOKEN_STRUCT:
        case TOKEN_INTERFACE:
        case TOKEN_TYPE:
        case TOKEN_INCLUDE:
        case TOKEN_IF:
        case TOKEN_FOR:
        case TOKEN_SWITCH:
        case TOKEN_RETURN:
        case TOKEN_BREAK:
        case TOKEN_CONTINUE:
        case TOKEN_DOT_KW:
        case TOKEN_HASH:
            return;
        default:
            parser_advance(parser);
            break;
        }
    }
}

void parser_synchronize_top(Parser *parser)
{
    parser->panic_mode = false;
    while (!parser_check(parser, TOKEN_EOF)) {
        if (parser->previous.kind == TOKEN_SEMICOLON) {
            if (!parser_check(parser, TOKEN_PUB) && !parser_check(parser, TOKEN_FN) &&
                !parser_check(parser, TOKEN_STRUCT) && !parser_check(parser, TOKEN_INTERFACE) &&
                !parser_check(parser, TOKEN_TYPE) && !parser_check(parser, TOKEN_INCLUDE) &&
                !parser_check(parser, TOKEN_HASH) && !parser_check(parser, TOKEN_EOF)) {
                parser_advance(parser);
            }
            return;
        }
        switch (parser->current.kind) {
        case TOKEN_PUB:
        case TOKEN_FN:
        case TOKEN_STRUCT:
        case TOKEN_INTERFACE:
        case TOKEN_TYPE:
        case TOKEN_INCLUDE:
        case TOKEN_HASH:
            return;
        default:
            parser_advance(parser);
            break;
        }
    }
}

void parser_append_node(Arena *arena, AstNode ***items, size_t *count,
                               size_t *capacity, AstNode *node)
{
    if (*count == *capacity) {
        size_t next_capacity = *capacity == 0 ? 8 : *capacity * 2;
        AstNode **next = arena_alloc(arena, next_capacity * sizeof(*next),
                                     alignof(*next));
        if (*count > 0) {
            memcpy(next, *items, *count * sizeof(*next));
        }
        *items = next;
        *capacity = next_capacity;
    }
    (*items)[(*count)++] = node;
}

void parser_append_token(Arena *arena, Token **items, size_t *count,
                                size_t *capacity, Token token)
{
    if (*count == *capacity) {
        size_t next_capacity = *capacity == 0 ? 16 : *capacity * 2;
        Token *next = arena_alloc(arena, next_capacity * sizeof(*next),
                                  alignof(*next));
        if (*count > 0) {
            memcpy(next, *items, *count * sizeof(*next));
        }
        *items = next;
        *capacity = next_capacity;
    }
    (*items)[(*count)++] = token;
}

bool token_is_type_start(TokenKind kind)
{
    switch (kind) {
    case TOKEN_IDENT:
    case TOKEN_INT:
    case TOKEN_FLOAT:
    case TOKEN_STRING:
    case TOKEN_LONGINT:
    case TOKEN_BOOL:
    case TOKEN_VEC:
    case TOKEN_STK:
    case TOKEN_ERR:
    case TOKEN_NIL:
    case TOKEN_MAIN:
    case TOKEN_STAR:
    case TOKEN_POW:
        return true;
    default:
        return false;
    }
}

AstNode *ast_identifier(Parser *parser, Token token)
{
    AstNode *node = ast_new(parser->arena, AST_IDENT_EXPR, token);
    node->as.ident_expr.name = token;
    return node;
}

static bool token_is_lower_camel(Token token)
{
    if (token.length == 0 ||
        !islower((unsigned char)token.start[0])) {
        return false;
    }
    for (size_t i = 1; i < token.length; i++) {
        if (!isalnum((unsigned char)token.start[i])) {
            return false;
        }
    }
    return true;
}

static bool token_is_upper_camel(Token token)
{
    if (token.length == 0 ||
        !isupper((unsigned char)token.start[0])) {
        return false;
    }
    for (size_t i = 1; i < token.length; i++) {
        if (!isalnum((unsigned char)token.start[i])) {
            return false;
        }
    }
    return true;
}

bool parser_validate_name(Parser *parser, Token token, bool type_name)
{
    bool valid = type_name ? token_is_upper_camel(token) : token_is_lower_camel(token);
    if (!valid) {
        parser_error_at(parser, token, type_name
                                      ? "Type name must use UpperCamelCase"
                                      : "Name must use lowerCamelCase");
        return false;
    }
    return true;
}
