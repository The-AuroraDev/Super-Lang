#ifndef SUPER_FILE_UTIL_H
#define SUPER_FILE_UTIL_H

#include <stddef.h>

/* Reads an entire file into a NUL-terminated heap buffer (caller frees).
 * Returns NULL when the file cannot be opened or read. */
char *source_file_read(const char *path, size_t *out_len);

#endif
