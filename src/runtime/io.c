#define _GNU_SOURCE
#include "super_runtime.h"
#include <stdio.h>
#include <stdlib.h>

void super_panic(const char *msg) {
    fprintf(stderr, "PANIC: %s\n", msg);
    abort();
}

void super_print(const char *str) {
    fputs(str, stdout);
}

SuperString super_read_line(const char *prompt) {
    if (prompt) fputs(prompt, stdout);
    fflush(stdout);
    char *line = NULL;
    size_t cap = 0;
    ssize_t len = getline(&line, &cap, stdin);
    if (len <= 0) {
        return (SuperString){NULL, 0};
    }
    if (line[len - 1] == '\n') line[--len] = '\0';
    return (SuperString){line, len};
}
