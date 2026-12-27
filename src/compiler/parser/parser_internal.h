#ifndef SUPER_PARSER_INTERNAL_H
#define SUPER_PARSER_INTERNAL_H

#include "compiler/parser/parser.h"

/* parser_core.c: token stream, diagnostics, synchronization and AST helpers */
bool token_equals(Token token, const char *text);
void parser_error_at(Parser *parser, Token token, const char *message);
void parser_error(Parser *parser, const char *message);
Token parser_peek(Parser *parser);
void parser_advance(Parser *parser);
bool parser_check(Parser *parser, TokenKind kind);
bool parser_check_ident(Parser *parser, const char *text);
bool parser_peek_is(Parser *parser, TokenKind kind);
bool parser_peek_ident(Parser *parser, const char *text);
bool parser_can_continue_expression(Parser *parser);
bool parser_match(Parser *parser, TokenKind kind);
bool parser_expect(Parser *parser, TokenKind kind, const char *message);
void parser_consume_semicolon(Parser *parser);
void parser_synchronize_statement(Parser *parser);
void parser_synchronize_top(Parser *parser);
void parser_append_node(Arena *arena, AstNode ***items, size_t *count,
                        size_t *capacity, AstNode *node);
void parser_append_token(Arena *arena, Token **items, size_t *count,
                         size_t *capacity, Token token);
bool token_is_type_start(TokenKind kind);
AstNode *ast_identifier(Parser *parser, Token token);
bool parser_validate_name(Parser *parser, Token token, bool type_name);

/* parser_type.c */
AstNode *parse_type(Parser *parser);
AstNode *parse_parameter_list(Parser *parser);
AstNode *parse_receiver(Parser *parser);
AstNode **parse_return_types(Parser *parser, size_t *return_type_count);

/* parser_decl.c */
AstNode *parse_file(Parser *parser);

/* parser_stmt.c */
AstNode *parse_block(Parser *parser);
AstNode *parse_statement(Parser *parser);

/* parser_expr.c */
AstNode *parse_expression(Parser *parser);

#endif
