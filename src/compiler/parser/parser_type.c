#include "compiler/parser/parser_internal.h"

static void parser_split_rshift(Parser *parser)
{
    Token second = parser->current;
    second.start += 1;
    second.length -= 1;
    second.offset += 1;
    second.column += 1;
    second.kind = TOKEN_GT;

    parser->current.start += 1;
    parser->current.length -= 1;
    parser->current.offset += 1;
    parser->current.column += 1;
    parser->current.kind = TOKEN_GT;
    parser->lookahead = second;
    parser->has_lookahead = true;
}

static bool parser_expect_type_close(Parser *parser)
{
    if (parser_match(parser, TOKEN_GT)) {
        return true;
    }
    if (parser_check(parser, TOKEN_RSHIFT)) {
        parser_split_rshift(parser);
        parser_advance(parser);
        return true;
    }
    parser_error(parser, "Expected '>' after generic type");
    return false;
}

AstNode *parse_type(Parser *parser)
{
    size_t pointer_depth = 0;
    while (parser_match(parser, TOKEN_STAR) || parser_match(parser, TOKEN_POW)) {
        pointer_depth += parser->previous.kind == TOKEN_POW ? 2 : 1;
    }

    if (!token_is_type_start(parser->current.kind)) {
        parser_error(parser, "Expected type");
        return NULL;
    }

    Token name = parser->current;
    if (name.kind == TOKEN_IDENT && !parser_validate_name(parser, name, true)) {
        return NULL;
    }
    parser_advance(parser);
    AstNode *base = ast_identifier(parser, name);
    AstNode *node = ast_new(parser->arena, AST_TYPE_EXPR, name);
    node->as.type_expr.base = base;
    node->as.type_expr.pointer_depth = pointer_depth;

    if (parser_match(parser, TOKEN_LT)) {
        AstNode **arguments = NULL;
        size_t argument_count = 0;
        size_t capacity = 0;
        if (!parser_check(parser, TOKEN_GT) && !parser_check(parser, TOKEN_RSHIFT)) {
            do {
                AstNode *argument = parse_type(parser);
                if (argument == NULL) {
                    return NULL;
                }
                parser_append_node(parser->arena, &arguments, &argument_count,
                                   &capacity, argument);
            } while (!parser_check(parser, TOKEN_GT) &&
                     !parser_check(parser, TOKEN_RSHIFT) &&
                     parser_match(parser, TOKEN_COMMA));
        }
        if (!parser_expect_type_close(parser)) {
            return NULL;
        }
        node->as.type_expr.arguments = arguments;
        node->as.type_expr.argument_count = argument_count;
    }
    return node;
}

static AstNode *parse_parameter(Parser *parser, AstNode *inherited_type)
{
    if (parser_check(parser, TOKEN_IDENT) &&
        (parser_peek_is(parser, TOKEN_COMMA) || parser_peek_is(parser, TOKEN_RPAREN))) {
        Token name = parser->current;
        if (!parser_validate_name(parser, name, false)) {
            return NULL;
        }
        parser_advance(parser);
        AstNode *node = ast_new(parser->arena, AST_VAR_DECL, name);
        node->as.var_decl.name = name;
        node->as.var_decl.type = inherited_type;
        return node;
    }

    if (parser_check(parser, TOKEN_IDENT) &&
        (parser_peek_is(parser, TOKEN_INT) || parser_peek_is(parser, TOKEN_FLOAT) ||
         parser_peek_is(parser, TOKEN_STRING) || parser_peek_is(parser, TOKEN_LONGINT) ||
         parser_peek_is(parser, TOKEN_BOOL) || parser_peek_is(parser, TOKEN_VEC) ||
         parser_peek_is(parser, TOKEN_STK) || parser_peek_is(parser, TOKEN_ERR) || parser_peek_is(parser, TOKEN_NIL) ||
         parser_peek_is(parser, TOKEN_STAR) || parser_peek_is(parser, TOKEN_POW))) {
        Token name = parser->current;
        if (!parser_validate_name(parser, name, false)) {
            return NULL;
        }
        parser_advance(parser);
        AstNode *type = parse_type(parser);
        if (type == NULL) {
            return NULL;
        }
        if (parser_check(parser, TOKEN_IDENT)) {
            parser_advance(parser);
        }
        AstNode *node = ast_new(parser->arena, AST_VAR_DECL, name);
        node->as.var_decl.name = name;
        node->as.var_decl.type = type;
        return node;
    }

    AstNode *type = parse_type(parser);
    if (type == NULL) {
        return NULL;
    }
    if (!parser_expect(parser, TOKEN_IDENT, "Expected parameter name")) {
        return NULL;
    }
    Token name = parser->previous;
    if (!parser_validate_name(parser, name, false)) {
        return NULL;
    }
    AstNode *node = ast_new(parser->arena, AST_VAR_DECL, name);
    node->as.var_decl.name = name;
    node->as.var_decl.type = type;
    return node;
}

AstNode *parse_parameter_list(Parser *parser)
{
    AstNode **parameters = NULL;
    size_t parameter_count = 0;
    size_t capacity = 0;
    AstNode *inherited_type = NULL;

    if (parser_match(parser, TOKEN_RPAREN)) {
        return NULL;
    }

    do {
        AstNode *parameter = parse_parameter(parser, inherited_type);
        if (parameter == NULL) {
            return NULL;
        }
        inherited_type = parameter->as.var_decl.type;
        parser_append_node(parser->arena, &parameters, &parameter_count,
                           &capacity, parameter);
    } while (parser_match(parser, TOKEN_COMMA) &&
             !parser_check(parser, TOKEN_RPAREN));

    if (!parser_expect(parser, TOKEN_RPAREN, "Expected ')' after parameters")) {
        return NULL;
    }
    AstNode *node = ast_new(parser->arena, AST_ARRAY_LIT, parser->previous);
    node->as.array_lit.elements = parameters;
    node->as.array_lit.element_count = parameter_count;
    return node;
}

AstNode *parse_receiver(Parser *parser)
{
    if (!parser_expect(parser, TOKEN_IDENT, "Expected receiver name")) {
        return NULL;
    }
    Token name = parser->previous;
    if (!parser_validate_name(parser, name, false)) {
        return NULL;
    }
    AstNode *type = parse_type(parser);
    if (type == NULL) {
        return NULL;
    }
    if (parser_check(parser, TOKEN_IDENT)) {
        parser_advance(parser);
    }
    AstNode *node = ast_new(parser->arena, AST_VAR_DECL, name);
    node->as.var_decl.name = name;
    node->as.var_decl.type = type;
    return node;
}

AstNode **parse_return_types(Parser *parser, size_t *return_type_count)
{
    AstNode **return_types = NULL;
    size_t count = 0;
    size_t capacity = 0;

    if (!parser_match(parser, TOKEN_ARROW)) {
        *return_type_count = 0;
        return NULL;
    }

    do {
        AstNode *type = parse_type(parser);
        if (type == NULL) {
            return NULL;
        }
        parser_append_node(parser->arena, &return_types, &count, &capacity, type);
    } while (parser_match(parser, TOKEN_COMMA));
    *return_type_count = count;
    return return_types;
}
