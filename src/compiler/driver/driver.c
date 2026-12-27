#include "compiler/driver/driver.h"
#include "compiler/driver/file_util.h"
#include "compiler/lexer/lexer.h"
#include "compiler/parser/parser.h"
#include "compiler/sema/sema.h"
#include "compiler/codegen/cgen.h"
#include "compiler/arena/arena.h"
#include <stdio.h>
#include <stdlib.h>

int driver_run(DriverConfig *config) {
    size_t len = 0;
    char *source = source_file_read(config->input_file, &len);
    if (!source) {
        fprintf(stderr, "Failed to open input file: %s\n", config->input_file);
        return 1;
    }

    Arena *arena = arena_new(0);
    Lexer *lexer = lexer_new(arena, source, len);
    Parser *parser = parser_new(arena, lexer);
    AstNode *ast = parser_parse(parser);

    if (parser->had_error) {
        free(source);
        arena_free(arena);
        return 1;
    }

    Sema *sema = sema_new(arena);
    if (!sema_analyze(sema, ast)) {
        free(source);
        arena_free(arena);
        return 1;
    }

    FILE *out = stdout;
    if (config->output_file) {
        out = fopen(config->output_file, "w");
        if (!out) {
            fprintf(stderr, "Failed to open output file: %s\n", config->output_file);
            free(source);
            arena_free(arena);
            return 1;
        }
    }

    CGen *cgen = cgen_new(arena, out);
    cgen_generate(cgen, ast);
    cgen_free(cgen);

    if (out != stdout) fclose(out);
    free(source);
    arena_free(arena);
    return 0;
}
