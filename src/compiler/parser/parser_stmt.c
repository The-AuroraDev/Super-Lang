#include "compiler/parser/parser_internal.h"

static bool parser_is_declaration_start(Parser *parser)
{
    if (parser_check(parser, TOKEN_VAR) || parser_check(parser, TOKEN_CONST) ||
        parser_check(parser, TOKEN_MUT)) {
        return true;
    }
    return parser_check(parser, TOKEN_IDENT) &&
           (token_is_type_start(parser_peek(parser).kind));
}

static AstNode *parse_variable_declaration(Parser *parser, Token modifier,
                                           bool consume_semicolon)
{
    if (modifier.kind != TOKEN_EOF) {
        parser_advance(parser);
    }
    if (!parser_expect(parser, TOKEN_IDENT, "Expected variable name")) {
        return NULL;
    }
    Token name = parser->previous;
    if (!parser_validate_name(parser, name, false)) {
        return NULL;
    }
    AstNode *type = NULL;
    if (!parser_check(parser, TOKEN_ASSIGN) && !parser_check(parser, TOKEN_SEMICOLON) &&
        !parser_check(parser, TOKEN_RBRACE) && !parser_check(parser, TOKEN_EOF)) {
        type = parse_type(parser);
        if (type == NULL) {
            return NULL;
        }
    }
    AstNode *init = NULL;
    if (parser_match(parser, TOKEN_ASSIGN)) {
        init = parse_expression(parser);
        if (init == NULL) {
            return NULL;
        }
    }
    if (consume_semicolon) {
        parser_consume_semicolon(parser);
    }

    AstNode *node = ast_new(parser->arena, AST_VAR_DECL, name);
    node->as.var_decl.name = name;
    node->as.var_decl.type = type;
    node->as.var_decl.init = init;
    node->as.var_decl.is_mut = modifier.kind == TOKEN_MUT;
    return node;
}

static AstNode *parse_if(Parser *parser)
{
    AstNode *condition = parse_expression(parser);
    if (condition == NULL) {
        return NULL;
    }
    AstNode *then_branch = parse_statement(parser);
    if (then_branch == NULL) {
        return NULL;
    }
    AstNode *else_branch = NULL;
    if (parser_match(parser, TOKEN_ELSE)) {
        else_branch = parse_statement(parser);
        if (else_branch == NULL) {
            return NULL;
        }
    }
    AstNode *node = ast_new(parser->arena, AST_IF_STMT, condition->token);
    node->as.if_stmt.condition = condition;
    node->as.if_stmt.then_branch = then_branch;
    node->as.if_stmt.else_branch = else_branch;
    return node;
}

static AstNode *parse_for(Parser *parser)
{
    Token loop_token = parser->previous;
    AstNode *init = NULL;
    AstNode *condition = NULL;
    AstNode *post = NULL;

    if (!parser_check(parser, TOKEN_SEMICOLON)) {
        if (parser_is_declaration_start(parser)) {
            Token modifier = (Token){0};
            init = parse_variable_declaration(parser, modifier, false);
        } else {
            init = parse_expression(parser);
        }
        if (init == NULL) {
            return NULL;
        }
    }

    if (parser_match(parser, TOKEN_SEMICOLON)) {
        if (!parser_check(parser, TOKEN_SEMICOLON) &&
            !parser_check(parser, TOKEN_LBRACE)) {
            condition = parse_expression(parser);
            if (condition == NULL) {
                return NULL;
            }
        }
        if (!parser_expect(parser, TOKEN_SEMICOLON,
                           "Expected ';' after loop condition")) {
            return NULL;
        }
        if (!parser_check(parser, TOKEN_LBRACE)) {
            post = parse_expression(parser);
            if (post == NULL) {
                return NULL;
            }
        }
        AstNode *body = parse_statement(parser);
        if (body == NULL) {
            return NULL;
        }
        AstNode *node = ast_new(parser->arena, AST_FOR_STMT, loop_token);
        node->as.for_stmt.init = init;
        node->as.for_stmt.condition = condition;
        node->as.for_stmt.post = post;
        node->as.for_stmt.body = body;
        return node;
    }

    condition = init;
    AstNode *body = parse_statement(parser);
    if (body == NULL) {
        return NULL;
    }
    AstNode *node = ast_new(parser->arena, AST_FOR_STMT, init->token);
    node->as.for_stmt.condition = condition;
    node->as.for_stmt.body = body;
    return node;
}

static AstNode *parse_switch(Parser *parser)
{
    AstNode *value = parse_expression(parser);
    if (value == NULL || !parser_expect(parser, TOKEN_LBRACE,
                                        "Expected '{' after switch value")) {
        return NULL;
    }

    AstNode **cases = NULL;
    size_t case_count = 0;
    size_t capacity = 0;
    AstNode *default_case = NULL;
    while (!parser_check(parser, TOKEN_RBRACE) && !parser_check(parser, TOKEN_EOF)) {
        AstNode *case_value = NULL;
        Token label = (Token){0};
        if (parser_match(parser, TOKEN_DEFAULT)) {
            label = parser->previous;
        } else {
            case_value = parse_expression(parser);
            if (case_value == NULL) {
                return NULL;
            }
            label = case_value->token;
        }
        if (!parser_expect(parser, TOKEN_COLON, "Expected ':' after case")) {
            return NULL;
        }
        AstNode *body = parse_statement(parser);
        if (body == NULL) {
            return NULL;
        }
        AstNode *case_node = ast_new(parser->arena, AST_SWITCH_CASE, label);
        case_node->as.switch_case.value = case_value;
        case_node->as.switch_case.label = label;
        case_node->as.switch_case.body = body;
        if (label.kind == TOKEN_DEFAULT) {
            default_case = case_node;
        } else {
            parser_append_node(parser->arena, &cases, &case_count, &capacity,
                               case_node);
        }
    }
    if (!parser_expect(parser, TOKEN_RBRACE, "Expected '}' after switch")) {
        return NULL;
    }
    parser_consume_semicolon(parser);

    AstNode *node = ast_new(parser->arena, AST_SWITCH_STMT, value->token);
    node->as.switch_stmt.expr = value;
    node->as.switch_stmt.cases = cases;
    node->as.switch_stmt.case_count = case_count;
    node->as.switch_stmt.default_case = default_case;
    return node;
}

static AstNode *parse_return(Parser *parser)
{
    AstNode **values = NULL;
    size_t value_count = 0;
    size_t capacity = 0;
    if (!parser_check(parser, TOKEN_SEMICOLON) && !parser_check(parser, TOKEN_RBRACE) &&
        !parser_check(parser, TOKEN_EOF)) {
        do {
            AstNode *value = parse_expression(parser);
            if (value == NULL) {
                return NULL;
            }
            parser_append_node(parser->arena, &values, &value_count, &capacity,
                               value);
        } while (parser_match(parser, TOKEN_COMMA));
    }
    parser_consume_semicolon(parser);
    AstNode *node = ast_new(parser->arena, AST_RETURN_STMT, parser->previous);
    node->as.return_stmt.values = values;
    node->as.return_stmt.value_count = value_count;
    return node;
}

static AstNode *parse_dot_statement(Parser *parser)
{
    Token keyword = parser->current;
    parser_advance(parser);
    AstNode *target = parse_expression(parser);
    if (target == NULL || !parser_expect(parser, TOKEN_ASSIGN,
                                         "Expected '=' after dot target")) {
        return NULL;
    }
    AstNode *value = parse_expression(parser);
    if (value == NULL) {
        return NULL;
    }
    parser_consume_semicolon(parser);
    AstNode *node = ast_new(parser->arena, AST_DOT_KW_STMT, keyword);
    node->as.dot_kw_stmt.target = target;
    node->as.dot_kw_stmt.value = value;
    return node;
}

static bool token_is_assignment(TokenKind kind)
{
    switch (kind) {
    case TOKEN_ASSIGN:
    case TOKEN_PLUS_ASSIGN:
    case TOKEN_MINUS_ASSIGN:
    case TOKEN_STAR_ASSIGN:
    case TOKEN_SLASH_ASSIGN:
    case TOKEN_PERCENT_ASSIGN:
    case TOKEN_POW_ASSIGN:
    case TOKEN_BIT_AND_ASSIGN:
    case TOKEN_BIT_OR_ASSIGN:
    case TOKEN_BIT_XOR_ASSIGN:
    case TOKEN_LSHIFT_ASSIGN:
    case TOKEN_RSHIFT_ASSIGN:
        return true;
    default:
        return false;
    }
}
AstNode *parse_block(Parser *parser)
{
    if (!parser_expect(parser, TOKEN_LBRACE, "Expected '{'")) {
        return NULL;
    }
    AstNode **statements = NULL;
    size_t statement_count = 0;
    size_t capacity = 0;
    while (!parser_check(parser, TOKEN_RBRACE) && !parser_check(parser, TOKEN_EOF)) {
        if (parser_match(parser, TOKEN_SEMICOLON)) {
            continue;
        }
        AstNode *statement = parse_statement(parser);
        if (statement == NULL) {
            if (parser->had_error) {
                parser_synchronize_statement(parser);
            }
            continue;
        }
        parser_append_node(parser->arena, &statements, &statement_count,
                           &capacity, statement);
    }
    if (!parser_expect(parser, TOKEN_RBRACE, "Expected '}' after block")) {
        return NULL;
    }
    AstNode *node = ast_new(parser->arena, AST_BLOCK_STMT, parser->previous);
    node->as.block_stmt.stmts = statements;
    node->as.block_stmt.stmt_count = statement_count;
    return node;
}

AstNode *parse_statement(Parser *parser)
{
    if (parser_check(parser, TOKEN_LBRACE)) {
        return parse_block(parser);
    }
    if (parser_check(parser, TOKEN_IF)) {
        parser_advance(parser);
        return parse_if(parser);
    }
    if (parser_check(parser, TOKEN_FOR)) {
        parser_advance(parser);
        return parse_for(parser);
    }
    if (parser_check(parser, TOKEN_SWITCH)) {
        parser_advance(parser);
        return parse_switch(parser);
    }
    if (parser_check(parser, TOKEN_RETURN)) {
        parser_advance(parser);
        return parse_return(parser);
    }
    if (parser_match(parser, TOKEN_BREAK)) {
        parser_consume_semicolon(parser);
        return ast_new(parser->arena, AST_BREAK_STMT, parser->previous);
    }
    if (parser_match(parser, TOKEN_CONTINUE)) {
        parser_consume_semicolon(parser);
        return ast_new(parser->arena, AST_CONTINUE_STMT, parser->previous);
    }
    if (parser_check(parser, TOKEN_DOT_KW)) {
        return parse_dot_statement(parser);
    }
    if (parser_is_declaration_start(parser)) {
        Token modifier = (Token){0};
        if (parser_check(parser, TOKEN_VAR) || parser_check(parser, TOKEN_CONST) ||
            parser_check(parser, TOKEN_MUT)) {
            modifier = parser->current;
        }
        return parse_variable_declaration(parser, modifier, true);
    }

    AstNode *expression = parse_expression(parser);
    if (expression == NULL) {
        return NULL;
    }
    if (token_is_assignment(parser->current.kind)) {
        Token op = parser->current;
        parser_advance(parser);
        AstNode *right = parse_expression(parser);
        if (right == NULL) {
            return NULL;
        }
        AstNode *node = ast_new(parser->arena, AST_ASSIGN_EXPR, op);
        node->as.assign_expr.left = expression;
        node->as.assign_expr.op = op;
        node->as.assign_expr.right = right;
        parser_consume_semicolon(parser);
        return node;
    }
    parser_consume_semicolon(parser);
    AstNode *node = ast_new(parser->arena, AST_EXPR_STMT, expression->token);
    node->as.expr_stmt.expr = expression;
    return node;
}
