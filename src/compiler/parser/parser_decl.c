#include "compiler/parser/parser_internal.h"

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
AstNode *parse_file(Parser *parser)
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
