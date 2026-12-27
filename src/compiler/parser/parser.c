#include "compiler/parser/parser.h"
#include "compiler/arena/arena.h"
#include <ctype.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static AstNode *parse_expression(Parser *parser);
static AstNode *parse_statement(Parser *parser);
static AstNode *parse_type(Parser *parser);
static AstNode *parse_block(Parser *parser);

static bool token_equals(Token token, const char *text)
{
    size_t length = strlen(text);
    return token.length == length && memcmp(token.start, text, length) == 0;
}

static void parser_error_at(Parser *parser, Token token, const char *message)
{
    if (parser->panic_mode) {
        return;
    }
    parser->panic_mode = true;
    parser->had_error = true;
    fprintf(stderr, "Error[E000] %zu:%zu: %s\n", token.line, token.column, message);
}

static void parser_error(Parser *parser, const char *message)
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

static Token parser_peek(Parser *parser)
{
    parser_fill_lookahead(parser);
    return parser->lookahead;
}

static void parser_advance(Parser *parser)
{
    parser->previous = parser->current;
    if (parser->has_lookahead) {
        parser->current = parser->lookahead;
        parser->has_lookahead = false;
    } else {
        parser->current = lexer_next(parser->lexer);
    }
}

static bool parser_check(Parser *parser, TokenKind kind)
{
    return parser->current.kind == kind;
}

static bool parser_check_ident(Parser *parser, const char *text)
{
    return parser->current.kind == TOKEN_IDENT && token_equals(parser->current, text);
}

static bool parser_peek_is(Parser *parser, TokenKind kind)
{
    return parser_peek(parser).kind == kind;
}

static bool parser_peek_ident(Parser *parser, const char *text)
{
    Token token = parser_peek(parser);
    return token.kind == TOKEN_IDENT && token_equals(token, text);
}

static bool parser_can_continue_expression(Parser *parser)
{
    return parser->delimiter_depth > 0 || parser->current.line == parser->previous.line;
}

static bool parser_match(Parser *parser, TokenKind kind)
{
    if (!parser_check(parser, kind)) {
        return false;
    }
    parser_advance(parser);
    return true;
}

static bool parser_expect(Parser *parser, TokenKind kind, const char *message)
{
    if (parser_match(parser, kind)) {
        return true;
    }
    parser_error(parser, message);
    return false;
}

static void parser_consume_semicolon(Parser *parser)
{
    parser_match(parser, TOKEN_SEMICOLON);
}

static void parser_synchronize_statement(Parser *parser)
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

static void parser_synchronize_top(Parser *parser)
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

static void parser_append_node(Arena *arena, AstNode ***items, size_t *count,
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

static void parser_append_token(Arena *arena, Token **items, size_t *count,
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

static bool token_is_type_start(TokenKind kind)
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

static AstNode *ast_identifier(Parser *parser, Token token)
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

static bool parser_validate_name(Parser *parser, Token token, bool type_name)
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

static AstNode *parse_type(Parser *parser)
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

static AstNode *parse_parameter_list(Parser *parser)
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

static AstNode *parse_receiver(Parser *parser)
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

static AstNode **parse_return_types(Parser *parser, size_t *return_type_count)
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

static AstNode *parse_function(Parser *parser)
{
    bool is_public = parser_match(parser, TOKEN_PUB);
    if (!parser_expect(parser, TOKEN_FN, "Expected 'fn'")) {
        return NULL;
    }

    AstNode *receiver = NULL;
    Token name = (Token){0};
    AstNode *parameter_array = NULL;
    if (parser_match(parser, TOKEN_LPAREN)) {
        receiver = parse_receiver(parser);
        if (receiver == NULL || !parser_expect(parser, TOKEN_RPAREN,
                                               "Expected ')' after receiver")) {
            return NULL;
        }
        if (!parser_expect(parser, TOKEN_IDENT, "Expected method name")) {
            return NULL;
        }
        name = parser->previous;
    } else {
        if (!parser_expect(parser, TOKEN_IDENT, "Expected function name")) {
            return NULL;
        }
        name = parser->previous;
        if (!parser_expect(parser, TOKEN_LPAREN, "Expected '(' after function name")) {
            return NULL;
        }
        parameter_array = parse_parameter_list(parser);
        if (parser->had_error && parser->current.kind != TOKEN_RPAREN &&
            parameter_array == NULL) {
            return NULL;
        }
    }
    if (!parser_validate_name(parser, name, false)) {
        return NULL;
    }

    size_t return_type_count = 0;
    AstNode **return_types = parse_return_types(parser, &return_type_count);
    if (parser->had_error && return_types == NULL &&
        parser->current.kind != TOKEN_LBRACE) {
        return NULL;
    }
    AstNode *body = parse_block(parser);
    if (body == NULL) {
        return NULL;
    }
    parser_consume_semicolon(parser);

    AstNode *node = ast_new(parser->arena, AST_FN_DECL, name);
    node->as.fn_decl.name = name;
    if (parameter_array != NULL) {
        node->as.fn_decl.params = parameter_array->as.array_lit.elements;
        node->as.fn_decl.param_count = parameter_array->as.array_lit.element_count;
    }
    node->as.fn_decl.return_types = return_types;
    node->as.fn_decl.return_type_count = return_type_count;
    node->as.fn_decl.body = body;
    node->as.fn_decl.is_pub = is_public;
    node->as.fn_decl.is_method = receiver != NULL;
    node->as.fn_decl.receiver = receiver;
    return node;
}

static AstNode *parse_struct(Parser *parser)
{
    bool is_public = parser_match(parser, TOKEN_PUB);
    if (!parser_expect(parser, TOKEN_STRUCT, "Expected 'struct'")) {
        return NULL;
    }
    if (!parser_expect(parser, TOKEN_IDENT, "Expected struct name")) {
        return NULL;
    }
    Token name = parser->previous;
    if (!parser_validate_name(parser, name, true)) {
        return NULL;
    }
    if (!parser_expect(parser, TOKEN_LBRACE, "Expected '{' after struct name")) {
        return NULL;
    }

    AstNode **fields = NULL;
    size_t field_count = 0;
    size_t capacity = 0;
    while (!parser_check(parser, TOKEN_RBRACE) && !parser_check(parser, TOKEN_EOF)) {
        parser_match(parser, TOKEN_PUB);
        if (!parser_expect(parser, TOKEN_IDENT, "Expected field name")) {
            return NULL;
        }
        Token field_name = parser->previous;
        if (!parser_validate_name(parser, field_name, false)) {
            return NULL;
        }
        AstNode *type = parse_type(parser);
        if (type == NULL) {
            return NULL;
        }
        AstNode *field = ast_new(parser->arena, AST_VAR_DECL, field_name);
        field->as.var_decl.name = field_name;
        field->as.var_decl.type = type;
        parser_append_node(parser->arena, &fields, &field_count, &capacity, field);
        parser_consume_semicolon(parser);
    }
    if (!parser_expect(parser, TOKEN_RBRACE, "Expected '}' after struct")) {
        return NULL;
    }
    parser_consume_semicolon(parser);

    AstNode *node = ast_new(parser->arena, AST_STRUCT_DECL, name);
    node->as.struct_decl.name = name;
    node->as.struct_decl.fields = fields;
    node->as.struct_decl.field_count = field_count;
    node->as.struct_decl.is_public = is_public;
    return node;
}

static AstNode *parse_interface_method(Parser *parser)
{
    bool is_public = parser_match(parser, TOKEN_PUB);
    bool has_fn = parser_match(parser, TOKEN_FN);
    if (!parser_expect(parser, TOKEN_IDENT, "Expected interface method name")) {
        return NULL;
    }
    Token name = parser->previous;
    if (!parser_validate_name(parser, name, false)) {
        return NULL;
    }
    if (!parser_expect(parser, TOKEN_LPAREN, "Expected '(' after method name")) {
        return NULL;
    }
    AstNode *parameter_array = parse_parameter_list(parser);
    if (parameter_array == NULL && parser->had_error) {
        return NULL;
    }
    size_t return_type_count = 0;
    AstNode **return_types = parse_return_types(parser, &return_type_count);
    if (parser->had_error && return_types == NULL &&
        !parser_check(parser, TOKEN_RBRACE) && !parser_check(parser, TOKEN_LBRACE)) {
        return NULL;
    }
    AstNode *body = NULL;
    if (parser_check(parser, TOKEN_LBRACE)) {
        body = parse_block(parser);
    }
    parser_consume_semicolon(parser);

    AstNode *node = ast_new(parser->arena, AST_FN_DECL, name);
    if (parameter_array != NULL) {
        node->as.fn_decl.params = parameter_array->as.array_lit.elements;
        node->as.fn_decl.param_count = parameter_array->as.array_lit.element_count;
    }
    node->as.fn_decl.return_types = return_types;
    node->as.fn_decl.return_type_count = return_type_count;
    node->as.fn_decl.body = body;
    node->as.fn_decl.is_pub = is_public;
    node->as.fn_decl.is_method = has_fn;
    return node;
}

static AstNode *parse_interface(Parser *parser)
{
    bool is_public = parser_match(parser, TOKEN_PUB);
    if (!parser_expect(parser, TOKEN_INTERFACE, "Expected 'interface'")) {
        return NULL;
    }
    if (!parser_expect(parser, TOKEN_IDENT, "Expected interface name")) {
        return NULL;
    }
    Token name = parser->previous;
    if (!parser_validate_name(parser, name, true)) {
        return NULL;
    }
    if (!parser_expect(parser, TOKEN_LBRACE, "Expected '{' after interface name")) {
        return NULL;
    }

    AstNode **methods = NULL;
    size_t method_count = 0;
    size_t capacity = 0;
    while (!parser_check(parser, TOKEN_RBRACE) && !parser_check(parser, TOKEN_EOF)) {
        AstNode *method = parse_interface_method(parser);
        if (method == NULL) {
            return NULL;
        }
        parser_append_node(parser->arena, &methods, &method_count, &capacity, method);
    }
    if (!parser_expect(parser, TOKEN_RBRACE, "Expected '}' after interface")) {
        return NULL;
    }
    parser_consume_semicolon(parser);

    AstNode *node = ast_new(parser->arena, AST_INTERFACE_DECL, name);
    node->as.interface_decl.name = name;
    node->as.interface_decl.methods = methods;
    node->as.interface_decl.method_count = method_count;
    node->as.interface_decl.is_public = is_public;
    return node;
}

static AstNode *parse_type_declaration(Parser *parser)
{
    if (!parser_expect(parser, TOKEN_TYPE, "Expected 'type'")) {
        return NULL;
    }
    if (!parser_expect(parser, TOKEN_IDENT, "Expected type name")) {
        return NULL;
    }
    Token name = parser->previous;
    if (!parser_validate_name(parser, name, true)) {
        return NULL;
    }
    AstNode *underlying = parse_type(parser);
    if (underlying == NULL) {
        return NULL;
    }
    parser_match(parser, TOKEN_DOT);
    parser_consume_semicolon(parser);

    AstNode *node = ast_new(parser->arena, AST_TYPE_DECL, name);
    node->as.type_decl.name = name;
    node->as.type_decl.underlying = underlying;
    return node;
}

static Token parse_dotted_name(Parser *parser)
{
    if (parser_check(parser, TOKEN_STRING_LIT)) {
        Token token = parser->current;
        parser_advance(parser);
        return token;
    }
    if (!parser_expect(parser, TOKEN_IDENT, "Expected name")) {
        return (Token){0};
    }
    Token start = parser->previous;
    Token end = start;
    if (!parser_validate_name(parser, start, false)) {
        return (Token){0};
    }
    while (parser_match(parser, TOKEN_DOT)) {
        if (!parser_expect(parser, TOKEN_IDENT, "Expected name after '.'")) {
            break;
        }
        end = parser->previous;
        if (!parser_validate_name(parser, end, false)) {
            return (Token){0};
        }
    }
    start.length = (size_t)(end.start + end.length - start.start);
    return start;
}

static AstNode *parse_import(Parser *parser)
{
    if (!parser_expect(parser, TOKEN_INCLUDE, "Expected 'include'")) {
        return NULL;
    }
    Token path = parse_dotted_name(parser);
    if (path.length == 0) {
        return NULL;
    }
    parser_consume_semicolon(parser);
    AstNode *node = ast_new(parser->arena, AST_IMPORT_DECL, path);
    node->as.import_decl.path = path;
    return node;
}

static AstNode *parse_package_directive(Parser *parser)
{
    if (!parser_expect(parser, TOKEN_HASH, "Expected package directive")) {
        return NULL;
    }

    if (parser_check(parser, TOKEN_GC) || parser_check_ident(parser, "GC")) {
        parser_advance(parser);
        if (!parser_expect(parser, TOKEN_ASSIGN, "Expected '=' after GC")) {
            return NULL;
        }
        bool enabled;
        if (parser_match(parser, TOKEN_TRUE)) {
            enabled = true;
        } else if (parser_match(parser, TOKEN_FALSE)) {
            enabled = false;
        } else {
            parser_error(parser, "Expected True or False");
            return NULL;
        }
        parser_consume_semicolon(parser);
        AstNode *node = ast_new(parser->arena, AST_GC_DIRECTIVE, parser->previous);
        node->as.gc_directive.enabled = enabled;
        return node;
    }

    if (!parser_check(parser, TOKEN_MAIN) && !parser_check_ident(parser, "main")) {
        parser_error(parser, "Expected package name");
        return NULL;
    }
    Token name = parser->current;
    if (!parser_validate_name(parser, name, false)) {
        return NULL;
    }
    parser_advance(parser);
    parser_consume_semicolon(parser);
    AstNode *node = ast_new(parser->arena, AST_PACKAGE_DECL, name);
    node->as.package_decl.name = name;
    return node;
}

static AstNode *parse_code_block(Parser *parser)
{
    if (!parser_expect(parser, TOKEN_HASH, "Expected '#' before code block")) {
        return NULL;
    }
    if (!parser_expect(parser, TOKEN_IDENT, "Expected 'code' after '#'")) {
        return NULL;
    }

    Token *tokens = NULL;
    size_t token_count = 0;
    size_t capacity = 0;
    while (!parser_check(parser, TOKEN_EOF)) {
        if (parser_check_ident(parser, "code") && parser_peek_is(parser, TOKEN_HASH)) {
            parser_advance(parser);
            parser_advance(parser);
            AstNode *node = ast_new(parser->arena, AST_CODE_BLOCK, parser->previous);
            node->as.code_block.tokens = tokens;
            node->as.code_block.token_count = token_count;
            return node;
        }
        parser_append_token(parser->arena, &tokens, &token_count, &capacity,
                            parser->current);
        parser_advance(parser);
    }
    parser_error(parser, "Expected 'code#'");
    return NULL;
}

static AstNode *parse_file_version(Parser *parser)
{
    if (!parser_expect(parser, TOKEN_IDENT, "Expected 'super'")) {
        return NULL;
    }
    if (!parser_expect(parser, TOKEN_IDENT, "Expected 'version'")) {
        return NULL;
    }
    if (!parser_match(parser, TOKEN_FLOAT_LIT) &&
        !parser_match(parser, TOKEN_INT_LIT) &&
        !parser_match(parser, TOKEN_IDENT)) {
        parser_error(parser, "Expected version value");
        return NULL;
    }

    Token start = parser->previous;
    Token end = start;
    if (parser_match(parser, TOKEN_DOT)) {
        if (!parser_expect(parser, TOKEN_INT_LIT, "Expected version component")) {
            return NULL;
        }
        end = parser->previous;
    }
    parser_consume_semicolon(parser);
    start.kind = TOKEN_IDENT;
    start.length = (size_t)(end.start + end.length - start.start);
    AstNode *node = ast_new(parser->arena, AST_FILE_VERSION, start);
    node->as.file_version.version = start;
    return node;
}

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

static AstNode *parse_expression(Parser *parser)
{
    return parse_binary(parser, 1);
}

static AstNode *parse_block(Parser *parser)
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

static AstNode *parse_statement(Parser *parser)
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

static AstNode *parse_top_level(Parser *parser)
{
    if (parser_check(parser, TOKEN_PUB)) {
        TokenKind next = parser_peek(parser).kind;
        if (next == TOKEN_STRUCT) {
            return parse_struct(parser);
        }
        if (next == TOKEN_INTERFACE) {
            return parse_interface(parser);
        }
        return parse_function(parser);
    }
    if (parser_check(parser, TOKEN_FN)) {
        return parse_function(parser);
    }
    if (parser_check(parser, TOKEN_STRUCT)) {
        return parse_struct(parser);
    }
    if (parser_check(parser, TOKEN_INTERFACE)) {
        return parse_interface(parser);
    }
    if (parser_check(parser, TOKEN_TYPE)) {
        return parse_type_declaration(parser);
    }
    if (parser_check(parser, TOKEN_INCLUDE)) {
        return parse_import(parser);
    }
    parser_error(parser, "Expected declaration");
    return NULL;
}

static AstNode *parse_file(Parser *parser)
{
    AstNode **declarations = NULL;
    size_t declaration_count = 0;
    size_t declaration_capacity = 0;
    AstNode **code_blocks = NULL;
    size_t code_block_count = 0;
    size_t code_block_capacity = 0;
    bool is_super_file = false;

    while (!parser_check(parser, TOKEN_EOF)) {
        if (parser_match(parser, TOKEN_SEMICOLON)) {
            continue;
        }
        if (parser_check(parser, TOKEN_HASH) && parser_peek_ident(parser, "code")) {
            AstNode *block = parse_code_block(parser);
            if (block == NULL) {
                return NULL;
            }
            parser_append_node(parser->arena, &code_blocks, &code_block_count,
                               &code_block_capacity, block);
            is_super_file = true;
            continue;
        }
        if (parser_check(parser, TOKEN_HASH)) {
            AstNode *directive = parse_package_directive(parser);
            if (directive == NULL) {
                return NULL;
            }
            parser_append_node(parser->arena, &declarations, &declaration_count,
                               &declaration_capacity, directive);
            continue;
        }
        if (parser_check_ident(parser, "super") && parser_peek_ident(parser, "version")) {
            AstNode *version = parse_file_version(parser);
            if (version == NULL) {
                return NULL;
            }
            parser_append_node(parser->arena, &declarations, &declaration_count,
                               &declaration_capacity, version);
            is_super_file = true;
            continue;
        }

        AstNode *declaration = parse_top_level(parser);
        if (declaration == NULL) {
            if (parser->had_error) {
                parser_synchronize_top(parser);
                continue;
            }
            return NULL;
        }
        parser_append_node(parser->arena, &declarations, &declaration_count,
                           &declaration_capacity, declaration);
    }

    if (is_super_file) {
        AstNode *node = ast_new(parser->arena, AST_SUPER_FILE, (Token){0});
        node->as.super_file.decls = declarations;
        node->as.super_file.decl_count = declaration_count;
        node->as.super_file.code_blocks = code_blocks;
        node->as.super_file.code_block_count = code_block_count;
        return node;
    }
    AstNode *node = ast_new(parser->arena, AST_FILE, (Token){0});
    node->as.file.decls = declarations;
    node->as.file.decl_count = declaration_count;
    return node;
}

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
