#include "compiler/parser/parser.h"
#include "compiler/lexer/lexer.h"
#include "compiler/arena/arena.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static AstNode *parse_source(const char *source, Parser **parser_out,
                             Arena **arena_out, Lexer **lexer_out)
{
    Arena *arena = arena_new(0);
    assert(arena != NULL);
    Lexer *lexer = lexer_new(arena, source, strlen(source));
    Parser *parser = parser_new(arena, lexer);
    AstNode *ast = parser_parse(parser);
    assert(parser->had_error == false);
    assert(ast != NULL);
    *parser_out = parser;
    *arena_out = arena;
    *lexer_out = lexer;
    return ast;
}

static void test_declarations(void)
{
    const char *source =
        "#main\n"
        "include fmt\n"
        "pub struct Point { x int; y float }\n"
        "interface Shape { area() -> float; scale(float value) }\n"
        "type UserId int.\n"
        "#GC = True\n"
        "fn (point Point) example -> int { return point.x + 1 }\n"
        "fn (value int value) legacy -> int { return value }\n"
        "pub fn add(int left, right) -> float, err { return left / 2, err }\n";
    Parser *parser;
    Arena *arena;
    Lexer *lexer;
    AstNode *ast = parse_source(source, &parser, &arena, &lexer);
    assert(ast->kind == AST_FILE);
    assert(ast->as.file.decl_count == 9);
    assert(ast->as.file.decls[0]->kind == AST_PACKAGE_DECL);
    assert(ast->as.file.decls[1]->kind == AST_IMPORT_DECL);
    assert(ast->as.file.decls[2]->kind == AST_STRUCT_DECL);
    assert(ast->as.file.decls[3]->kind == AST_INTERFACE_DECL);
    assert(ast->as.file.decls[4]->kind == AST_TYPE_DECL);
    assert(ast->as.file.decls[5]->kind == AST_GC_DIRECTIVE);
    assert(ast->as.file.decls[6]->kind == AST_FN_DECL);
    assert(ast->as.file.decls[7]->kind == AST_FN_DECL);
    assert(ast->as.file.decls[8]->kind == AST_FN_DECL);
    assert(ast->as.file.decls[8]->as.fn_decl.return_type_count == 2);
    (void)parser;
    (void)lexer;
    arena_free(arena);
}

static void test_methods_and_types(void)
{
    const char *source =
        "fn (box Box) size -> int { return 1 }\n"
        "fn nested() { value vec<vec<int>> }\n"
        "fn pointer(box *Box, count **int) {}\n";
    Parser *parser;
    Arena *arena;
    Lexer *lexer;
    AstNode *ast = parse_source(source, &parser, &arena, &lexer);
    assert(ast->kind == AST_FILE);
    assert(ast->as.file.decl_count == 3);
    assert(ast->as.file.decls[0]->as.fn_decl.is_method);
    assert(ast->as.file.decls[1]->as.fn_decl.body->as.block_stmt.stmt_count == 1);
    (void)parser;
    (void)lexer;
    arena_free(arena);
}

static void test_variables_and_arrays(void)
{
    const char *source =
        "fn arrays() {\n"
        "    var name string = \"Super\"\n"
        "    const limit int = 10\n"
        "    mut count int = 0\n"
        "    fixed = {\"1\", \"2\", \"3\"}[3]\n"
        "    dynamic = {\"1\", \"2\", \"3\"}[...]\n"
        "    matrix = {\"1\", \"2\"}, {\"3\", \"4\", \"5\"} [2][3]\n"
        "    value int = 5\n"
        "    *target = &value\n"
        "    *target = 10\n"
        "}\n";
    Parser *parser;
    Arena *arena;
    Lexer *lexer;
    AstNode *ast = parse_source(source, &parser, &arena, &lexer);
    AstNode *body = ast->as.file.decls[0]->as.fn_decl.body;
    assert(body->as.block_stmt.stmt_count == 9);
    assert(body->as.block_stmt.stmts[3]->kind == AST_ASSIGN_EXPR);
    assert(body->as.block_stmt.stmts[3]->as.assign_expr.right->kind == AST_ARRAY_LIT);
    assert(body->as.block_stmt.stmts[4]->as.assign_expr.right->as.array_lit.dim_count == 1);
    assert(body->as.block_stmt.stmts[5]->as.assign_expr.right->as.array_lit.dim_count == 2);
    (void)parser;
    (void)lexer;
    arena_free(arena);
}

static void test_control_flow(void)
{
    const char *source =
        "fn control(ErrorValue errValue) {\n"
        "    if err != nil { out(err) } else { out(\"nil\") }\n"
        "    for True { break }\n"
        "    for i <= 10 { i++ }\n"
        "    for i int=0; i<=10; i++ { continue }\n"
        "    switch 4 {\n"
        "        \"1\": out(\"1\")\n"
        "        \"2\": { out(\"2\") }\n"
        "        default: out(\"default\")\n"
        "    }\n"
        "}\n";
    Parser *parser;
    Arena *arena;
    Lexer *lexer;
    AstNode *ast = parse_source(source, &parser, &arena, &lexer);
    AstNode *body = ast->as.file.decls[0]->as.fn_decl.body;
    assert(body->as.block_stmt.stmt_count == 5);
    assert(body->as.block_stmt.stmts[0]->kind == AST_IF_STMT);
    assert(body->as.block_stmt.stmts[1]->kind == AST_FOR_STMT);
    assert(body->as.block_stmt.stmts[2]->kind == AST_FOR_STMT);
    assert(body->as.block_stmt.stmts[3]->as.for_stmt.init != NULL);
    assert(body->as.block_stmt.stmts[4]->kind == AST_SWITCH_STMT);
    assert(body->as.block_stmt.stmts[4]->as.switch_stmt.case_count == 2);
    assert(body->as.block_stmt.stmts[4]->as.switch_stmt.default_case != NULL);
    (void)parser;
    (void)lexer;
    arena_free(arena);
}

static void test_operators_and_calls(void)
{
    const char *source =
        "fn operators(value int) {\n"
        "    value = (1 + 2) * 3 / 4 % 5 ** 2\n"
        "    value **= 2\n"
        "    value ^= 1\n"
        "    value &= 1\n"
        "    value |= 1\n"
        "    value <<= 1\n"
        "    value >>= 1\n"
        "    first = value == 1 and value != 2 or !value\n"
        "    second = value & 1 | 2 ^ 3 << 1 >> 1\n"
        "    third = 1 × 2\n"
        "    fourth = 1 ≠ 2\n"
        "    fmt.printf(\"%d\", value)\n"
        "    text = in(\"input: \")\n"
        "    out(text)\n"
        "    say(\"1\")\n"
        "    result = listen(\"i\")\n"
        "    dot target = add(1, 2)\n"
        "    ToDot()\n"
        "    maybe()?\n"
        "    typed = value as longint\n"
        "}\n";
    Parser *parser;
    Arena *arena;
    Lexer *lexer;
    AstNode *ast = parse_source(source, &parser, &arena, &lexer);
    AstNode *body = ast->as.file.decls[0]->as.fn_decl.body;
    assert(body->as.block_stmt.stmt_count == 20);
    assert(body->as.block_stmt.stmts[14]->as.expr_stmt.expr->kind == AST_SAY_EXPR);
    assert(body->as.block_stmt.stmts[15]->as.assign_expr.right->kind == AST_LISTEN_EXPR);
    assert(body->as.block_stmt.stmts[17]->as.expr_stmt.expr->kind == AST_TO_DOT_EXPR);
    assert(body->as.block_stmt.stmts[19]->as.assign_expr.right->kind == AST_TYPE_ASSERT);
    (void)parser;
    (void)lexer;
    arena_free(arena);
}

static void test_stack_calls(void)
{
    const char *source =
        "fn stack() {\n"
        "    values stk<int>\n"
        "    values.push(1)\n"
        "    value = values.pop()\n"
        "    top = values.top()\n"
        "    size = values.size()\n"
        "    empty = values.empty()\n"
        "    cwd = os.pwd()\n"
        "    root = math.sqrt(4.0)\n"
        "}\n";
    Parser *parser;
    Arena *arena;
    Lexer *lexer;
    AstNode *ast = parse_source(source, &parser, &arena, &lexer);
    AstNode *body = ast->as.file.decls[0]->as.fn_decl.body;
    assert(body->as.block_stmt.stmt_count == 8);
    (void)parser;
    (void)lexer;
    arena_free(arena);
}

static void test_super_file(void)
{
    const char *source =
        "super version 0.0.1\n"
        "\n"
        "#code\n"
        "a = \"super\"\n"
        "build {\n"
        "    (a) build main.super\n"
        "} build\n"
        "code#\n";
    Parser *parser;
    Arena *arena;
    Lexer *lexer;
    AstNode *ast = parse_source(source, &parser, &arena, &lexer);
    assert(ast->kind == AST_SUPER_FILE);
    assert(ast->as.super_file.decl_count == 1);
    assert(ast->as.super_file.decls[0]->kind == AST_FILE_VERSION);
    assert(ast->as.super_file.code_block_count == 1);
    assert(ast->as.super_file.code_blocks[0]->as.code_block.token_count > 0);
    (void)parser;
    (void)lexer;
    arena_free(arena);
}

int main(void)
{
    test_declarations();
    test_methods_and_types();
    test_variables_and_arrays();
    test_control_flow();
    test_operators_and_calls();
    test_stack_calls();
    test_super_file();
    printf("All parser tests passed!\n");
    return 0;
}
