#include "super_runtime.h"
#include <stdlib.h>
#include <string.h>

void *super_alloc(size_t size) {
    void *ptr = malloc(size);
    if (!ptr) {
        super_panic("Out of memory");
    }
    return memset(ptr, 0, size);
}

void *super_realloc(void *ptr, size_t old_size, size_t new_size) {
    (void)old_size;
    void *new_ptr = realloc(ptr, new_size);
    if (!new_ptr) {
        super_panic("Out of memory");
    }
    return new_ptr;
}

void super_free(void *ptr) {
    free(ptr);
}
