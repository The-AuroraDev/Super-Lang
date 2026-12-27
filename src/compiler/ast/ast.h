#ifndef SUPER_AST_H
#define SUPER_AST_H

#include <stdbool.h>
#include "compiler/arena/arena.h"
#include "compiler/lexer/token.h"

typedef enum {
    AST_FILE,
    AST_PACKAGE_DECL,
    AST_IMPORT_DECL,
    AST_FN_DECL,
    AST_STRUCT_DECL,
    AST_INTERFACE_DECL,
    AST_TYPE_DECL,
    AST_TYPE_EXPR,
    AST_VAR_DECL,
    AST_ASSIGN_EXPR,
    AST_BINARY_EXPR,
    AST_UNARY_EXPR,
    AST_CALL_EXPR,
    AST_INDEX_EXPR,
    AST_DOT_EXPR,
    AST_IDENT_EXPR,
    AST_INT_LIT,
    AST_FLOAT_LIT,
    AST_STRING_LIT,
    AST_CHAR_LIT,
    AST_BOOL_LIT,
    AST_NIL_LIT,
    AST_ELLIPSIS,
    AST_ARRAY_LIT,
    AST_BLOCK_STMT,
    AST_IF_STMT,
    AST_FOR_STMT,
    AST_SWITCH_STMT,
    AST_SWITCH_CASE,
    AST_RETURN_STMT,
    AST_BREAK_STMT,
    AST_CONTINUE_STMT,
    AST_EXPR_STMT,
    AST_DOT_KW_STMT,
    AST_TO_DOT_EXPR,
    AST_TRY_EXPR,
    AST_TYPE_ASSERT,
    AST_SAY_EXPR,
    AST_LISTEN_EXPR,
    AST_GC_DIRECTIVE,
    AST_SUPER_FILE,
    AST_FILE_VERSION,
    AST_CODE_BLOCK,
    AST_DEPENDENCY,
} AstKind;

typedef struct AstNode AstNode;

struct AstNode {
    AstKind kind;
    Token token;
    union {
        struct {
            AstNode **decls;
            size_t decl_count;
        } file;
        struct {
            Token name;
        } package_decl;
        struct {
            Token path;
        } import_decl;
        struct {
            Token name;
            AstNode **params;
            size_t param_count;
            AstNode **return_types;
            size_t return_type_count;
            AstNode *body;
            bool is_pub;
            bool is_method;
            AstNode *receiver;
        } fn_decl;
        struct {
            Token name;
            AstNode **fields;
            size_t field_count;
            bool is_public;
        } struct_decl;
        struct {
            Token name;
            AstNode **methods;
            size_t method_count;
            bool is_public;
        } interface_decl;
        struct {
            Token name;
            AstNode *underlying;
        } type_decl;
        struct {
            AstNode *base;
            AstNode **arguments;
            size_t argument_count;
            size_t pointer_depth;
        } type_expr;
        struct {
            Token name;
            AstNode *type;
            AstNode *init;
            bool is_mut;
        } var_decl;
        struct {
            AstNode *left;
            Token op;
            AstNode *right;
        } assign_expr;
        struct {
            AstNode *left;
            Token op;
            AstNode *right;
        } binary_expr;
        struct {
            Token op;
            AstNode *operand;
        } unary_expr;
        struct {
            AstNode *callee;
            AstNode **args;
            size_t arg_count;
        } call_expr;
        struct {
            AstNode *object;
            AstNode *index;
        } index_expr;
        struct {
            AstNode *object;
            Token field;
        } dot_expr;
        struct {
            Token name;
        } ident_expr;
        struct {
            Token value;
        } int_lit;
        struct {
            Token value;
        } float_lit;
        struct {
            Token value;
        } string_lit;
        struct {
            Token value;
        } bool_lit;
        struct {
            AstNode **elements;
            size_t element_count;
            AstNode **dimensions;
            size_t dim_count;
        } array_lit;
        struct {
            AstNode **stmts;
            size_t stmt_count;
        } block_stmt;
        struct {
            AstNode *condition;
            AstNode *then_branch;
            AstNode *else_branch;
        } if_stmt;
        struct {
            AstNode *init;
            AstNode *condition;
            AstNode *post;
            AstNode *body;
        } for_stmt;
        struct {
            AstNode *expr;
            AstNode **cases;
            size_t case_count;
            AstNode *default_case;
        } switch_stmt;
        struct {
            AstNode *value;
            Token label;
            AstNode *body;
        } switch_case;
        struct {
            AstNode **values;
            size_t value_count;
        } return_stmt;
        struct {
            AstNode *expr;
        } expr_stmt;
        struct {
            AstNode *target;
            AstNode *value;
        } dot_kw_stmt;
        struct {
            AstNode *expr;
        } to_dot_expr;
        struct {
            AstNode *expr;
        } try_expr;
        struct {
            AstNode *expr;
            AstNode *type;
        } type_assert;
        struct {
            AstNode *channel;
            AstNode *value;
        } say_expr;
        struct {
            AstNode *channel;
        } listen_expr;
        struct {
            bool enabled;
        } gc_directive;
        struct {
            AstNode **decls;
            size_t decl_count;
            AstNode **code_blocks;
            size_t code_block_count;
        } super_file;
        struct {
            Token *tokens;
            size_t token_count;
        } code_block;
        struct {
            Token version;
        } file_version;
        struct {
            Token name;
            Token version;
        } dependency;
    } as;
};

AstNode *ast_new(Arena *arena, AstKind kind, Token token);
void ast_print(AstNode *node, int indent);

#endif
