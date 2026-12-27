#include "compiler/parser/parser_internal.h"

static AstNode *parse_array_brace(Parser *parser)
{
    if (!parser_expect(parser, TOKEN_LBRACE, "Expected '{'")) {
        return NULL;
    }
    parser->delimiter_depth++;
    AstNode **elements = NULL;
    size_t element_count = 0;
    size_t capacity = 0;
    if (!parser_check(parser, TOKEN_RBRACE)) {
        do {
            if (parser_check(parser, TOKEN_RBRACE)) {
                break;
            }
            AstNode *element = parse_expression(parser);
            if (element == NULL) {
                parser->delimiter_depth--;
                return NULL;
            }
            parser_append_node(parser->arena, &elements, &element_count,
                               &capacity, element);
        } while (parser_match(parser, TOKEN_COMMA));
    }
    if (!parser_expect(parser, TOKEN_RBRACE, "Expected '}' after array values")) {
        parser->delimiter_depth--;
        return NULL;
    }
    parser->delimiter_depth--;
    AstNode *node = ast_new(parser->arena, AST_ARRAY_LIT, parser->previous);
    node->as.array_lit.elements = elements;
    node->as.array_lit.element_count = element_count;
    return node;
}

static AstNode *parse_array_literal(Parser *parser)
{
    AstNode *first = parse_array_brace(parser);
    if (first == NULL) {
        return NULL;
    }
    if (parser_can_continue_expression(parser) && parser_check(parser, TOKEN_COMMA) &&
        parser_peek_is(parser, TOKEN_LBRACE)) {
        AstNode **groups = NULL;
        size_t group_count = 0;
        size_t capacity = 0;
        parser_append_node(parser->arena, &groups, &group_count, &capacity, first);
        while (parser_can_continue_expression(parser) &&
               parser_check(parser, TOKEN_COMMA) && parser_peek_is(parser, TOKEN_LBRACE)) {
            parser_advance(parser);
            AstNode *group = parse_array_brace(parser);
            if (group == NULL) {
                return NULL;
            }
            parser_append_node(parser->arena, &groups, &group_count, &capacity,
                               group);
        }
        first = ast_new(parser->arena, AST_ARRAY_LIT, parser->previous);
        first->as.array_lit.elements = groups;
        first->as.array_lit.element_count = group_count;
    }

    AstNode **dimensions = NULL;
    size_t dimension_count = 0;
    size_t capacity = 0;
    while (parser_can_continue_expression(parser) &&
           parser_match(parser, TOKEN_LBRACKET)) {
        AstNode *dimension;
        if (parser_match(parser, TOKEN_ELLIPSIS)) {
            dimension = ast_new(parser->arena, AST_ELLIPSIS, parser->previous);
        } else {
            dimension = parse_expression(parser);
            if (dimension == NULL) {
                return NULL;
            }
        }
        if (!parser_expect(parser, TOKEN_RBRACKET,
                           "Expected ']' after array size")) {
            return NULL;
        }
        parser_append_node(parser->arena, &dimensions, &dimension_count,
                           &capacity, dimension);
    }
    first->as.array_lit.dimensions = dimensions;
    first->as.array_lit.dim_count = dimension_count;
    return first;
}

static AstNode *parse_primary(Parser *parser)
{
    if (parser_match(parser, TOKEN_INT_LIT)) {
        AstNode *node = ast_new(parser->arena, AST_INT_LIT, parser->previous);
        node->as.int_lit.value = parser->previous;
        return node;
    }
    if (parser_match(parser, TOKEN_FLOAT_LIT)) {
        AstNode *node = ast_new(parser->arena, AST_FLOAT_LIT, parser->previous);
        node->as.float_lit.value = parser->previous;
        return node;
    }
    if (parser_match(parser, TOKEN_STRING_LIT)) {
        AstNode *node = ast_new(parser->arena, AST_STRING_LIT, parser->previous);
        node->as.string_lit.value = parser->previous;
        return node;
    }
    if (parser_match(parser, TOKEN_CHAR_LIT)) {
        return ast_new(parser->arena, AST_CHAR_LIT, parser->previous);
    }
    if (parser_match(parser, TOKEN_TRUE) || parser_match(parser, TOKEN_FALSE)) {
        AstNode *node = ast_new(parser->arena, AST_BOOL_LIT, parser->previous);
        node->as.bool_lit.value = parser->previous;
        return node;
    }
    if (parser_match(parser, TOKEN_NIL)) {
        return ast_new(parser->arena, AST_NIL_LIT, parser->previous);
    }
    if (parser_check(parser, TOKEN_IDENT) || parser_check(parser, TOKEN_ERR) ||
        parser_check(parser, TOKEN_MAIN) || parser_check(parser, TOKEN_IN) ||
        parser_check(parser, TOKEN_OUT) || parser_check(parser, TOKEN_SAY) ||
        parser_check(parser, TOKEN_LISTEN) || parser_check(parser, TOKEN_INT) ||
        parser_check(parser, TOKEN_FLOAT) || parser_check(parser, TOKEN_STRING) ||
        parser_check(parser, TOKEN_LONGINT) || parser_check(parser, TOKEN_BOOL) ||
        parser_check(parser, TOKEN_VEC) || parser_check(parser, TOKEN_STK)) {
        Token token = parser->current;
        parser_advance(parser);
        return ast_identifier(parser, token);
    }
    if (parser_match(parser, TOKEN_LPAREN)) {
        parser->delimiter_depth++;
        AstNode *expression = parse_expression(parser);
        bool valid = expression != NULL &&
                     parser_expect(parser, TOKEN_RPAREN,
                                    "Expected ')' after expression");
        parser->delimiter_depth--;
        if (!valid) {
            return NULL;
        }
        return expression;
    }
    if (parser_check(parser, TOKEN_LBRACE)) {
        return parse_array_literal(parser);
    }
    parser_error(parser, "Expected expression");
    return NULL;
}

static AstNode *parse_call_arguments(Parser *parser)
{
    AstNode **arguments = NULL;
    size_t argument_count = 0;
    size_t capacity = 0;
    if (parser_match(parser, TOKEN_RPAREN)) {
        AstNode *node = ast_new(parser->arena, AST_ARRAY_LIT, parser->previous);
        node->as.array_lit.elements = arguments;
        node->as.array_lit.element_count = argument_count;
        return node;
    }
    do {
        AstNode *argument = parse_expression(parser);
        if (argument == NULL) {
            return NULL;
        }
        parser_append_node(parser->arena, &arguments, &argument_count,
                           &capacity, argument);
    } while (parser_match(parser, TOKEN_COMMA));
    if (!parser_expect(parser, TOKEN_RPAREN, "Expected ')' after arguments")) {
        return NULL;
    }
    AstNode *node = ast_new(parser->arena, AST_ARRAY_LIT, parser->previous);
    node->as.array_lit.elements = arguments;
    node->as.array_lit.element_count = argument_count;
    return node;
}

static AstNode *parse_postfix(Parser *parser, AstNode *expression)
{
    for (;;) {
        if (!parser_can_continue_expression(parser)) {
            return expression;
        }
        if (parser_match(parser, TOKEN_LPAREN)) {
            parser->delimiter_depth++;
            AstNode *arguments = parse_call_arguments(parser);
            parser->delimiter_depth--;
            if (arguments == NULL) {
                return NULL;
            }
            if (expression->kind == AST_IDENT_EXPR) {
                Token name = expression->as.ident_expr.name;
                if (token_equals(name, "say") &&
                    arguments->as.array_lit.element_count == 1) {
                    expression = ast_new(parser->arena, AST_SAY_EXPR, name);
                    expression->as.say_expr.value =
                        arguments->as.array_lit.elements[0];
                    continue;
                }
                if (token_equals(name, "listen") &&
                    arguments->as.array_lit.element_count == 1) {
                    expression = ast_new(parser->arena, AST_LISTEN_EXPR, name);
                    expression->as.listen_expr.channel =
                        arguments->as.array_lit.elements[0];
                    continue;
                }
                if (token_equals(name, "ToDot") &&
                    arguments->as.array_lit.element_count == 0) {
                    expression = ast_new(parser->arena, AST_TO_DOT_EXPR, name);
                    continue;
                }
            }
            AstNode *node = ast_new(parser->arena, AST_CALL_EXPR, expression->token);
            node->as.call_expr.callee = expression;
            node->as.call_expr.args = arguments->as.array_lit.elements;
            node->as.call_expr.arg_count = arguments->as.array_lit.element_count;
            expression = node;
            continue;
        }
        if (parser_match(parser, TOKEN_LBRACKET)) {
            parser->delimiter_depth++;
            AstNode *index = parse_expression(parser);
            bool valid = index != NULL && parser_expect(parser, TOKEN_RBRACKET,
                                                         "Expected ']' after index");
            parser->delimiter_depth--;
            if (!valid) {
                return NULL;
            }
            AstNode *node = ast_new(parser->arena, AST_INDEX_EXPR, expression->token);
            node->as.index_expr.object = expression;
            node->as.index_expr.index = index;
            expression = node;
            continue;
        }
        if (parser_match(parser, TOKEN_DOT)) {
            if (!parser_expect(parser, TOKEN_IDENT, "Expected field or method name")) {
                return NULL;
            }
            Token field = parser->previous;
            AstNode *node = ast_new(parser->arena, AST_DOT_EXPR, expression->token);
            node->as.dot_expr.object = expression;
            node->as.dot_expr.field = field;
            expression = node;
            continue;
        }
        if (parser_match(parser, TOKEN_AS)) {
            AstNode *type = parse_type(parser);
            if (type == NULL) {
                return NULL;
            }
            AstNode *node = ast_new(parser->arena, AST_TYPE_ASSERT, expression->token);
            node->as.type_assert.expr = expression;
            node->as.type_assert.type = type;
            expression = node;
            continue;
        }
        if (parser_match(parser, TOKEN_QUESTION)) {
            AstNode *node = ast_new(parser->arena, AST_TRY_EXPR, expression->token);
            node->as.try_expr.expr = expression;
            expression = node;
            continue;
        }
        if (parser_check(parser, TOKEN_INC) || parser_check(parser, TOKEN_DEC)) {
            Token op = parser->current;
            parser_advance(parser);
            AstNode *node = ast_new(parser->arena, AST_UNARY_EXPR, op);
            node->as.unary_expr.op = op;
            node->as.unary_expr.operand = expression;
            expression = node;
            continue;
        }
        return expression;
    }
}

static AstNode *parse_unary(Parser *parser)
{
    if (parser_check(parser, TOKEN_MINUS) || parser_check(parser, TOKEN_NOT) ||
        parser_check(parser, TOKEN_STAR) || parser_check(parser, TOKEN_AMPERSAND) ||
        parser_check(parser, TOKEN_BIT_NOT)) {
        Token op = parser->current;
        parser_advance(parser);
        AstNode *operand = parse_unary(parser);
        if (operand == NULL) {
            return NULL;
        }
        AstNode *node = ast_new(parser->arena, AST_UNARY_EXPR, op);
        node->as.unary_expr.op = op;
        node->as.unary_expr.operand = operand;
        return parse_postfix(parser, node);
    }
    AstNode *primary = parse_primary(parser);
    if (primary == NULL) {
        return NULL;
    }
    return parse_postfix(parser, primary);
}

static int binary_precedence(TokenKind kind)
{
    switch (kind) {
    case TOKEN_OR: return 1;
    case TOKEN_AND: return 2;
    case TOKEN_BIT_OR: return 3;
    case TOKEN_BIT_XOR: return 4;
    case TOKEN_BIT_AND:
    case TOKEN_AMPERSAND: return 5;
    case TOKEN_EQ:
    case TOKEN_NEQ: return 6;
    case TOKEN_LT:
    case TOKEN_LE:
    case TOKEN_GT:
    case TOKEN_GE: return 7;
    case TOKEN_LSHIFT:
    case TOKEN_RSHIFT: return 8;
    case TOKEN_PLUS:
    case TOKEN_MINUS: return 9;
    case TOKEN_STAR:
    case TOKEN_SLASH:
    case TOKEN_PERCENT: return 10;
    case TOKEN_POW: return 11;
    default: return 0;
    }
}

static AstNode *parse_binary(Parser *parser, int minimum_precedence)
{
    AstNode *left = parse_unary(parser);
    if (left == NULL) {
        return NULL;
    }
    for (;;) {
        if (!parser_can_continue_expression(parser)) {
            return left;
        }
        int precedence = binary_precedence(parser->current.kind);
        if (precedence == 0 || precedence < minimum_precedence) {
            return left;
        }
        Token op = parser->current;
        parser_advance(parser);
        int next_minimum = op.kind == TOKEN_POW ? precedence : precedence + 1;
        AstNode *right = parse_binary(parser, next_minimum);
        if (right == NULL) {
            return NULL;
        }
        AstNode *node = ast_new(parser->arena, AST_BINARY_EXPR, op);
        node->as.binary_expr.left = left;
        node->as.binary_expr.op = op;
        node->as.binary_expr.right = right;
        left = node;
    }
}

AstNode *parse_expression(Parser *parser)
{
    return parse_binary(parser, 1);
}
