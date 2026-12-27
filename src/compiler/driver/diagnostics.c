#include "compiler/driver/diagnostics.h"
#include <stdio.h>

static const char *diag_prefix(DiagLevel level) {
    switch (level) {
        case DIAG_ERROR: return "error";
        case DIAG_WARNING: return "warning";
        case DIAG_NOTE: return "note";
        case DIAG_HELP: return "help";
    }
    return "error";
}

void diag_report(DiagLevel level, Token token, const char *message) {
    const char *prefix = diag_prefix(level);
    fprintf(stderr, "%s[%zu:%zu] %s: %s\n",
            prefix, token.line, token.column, prefix, message);
}

void diag_report_at(DiagLevel level, const char *file, size_t line, size_t col, const char *message) {
    (void)file;
    const char *prefix = diag_prefix(level);
    fprintf(stderr, "%s[%zu:%zu] %s: %s\n", prefix, line, col, prefix, message);
}
