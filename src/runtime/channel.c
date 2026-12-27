#include "super_runtime.h"

typedef struct {
    void *buffer;
    size_t elem_size;
    size_t cap;
    size_t head;
    size_t tail;
    size_t count;
    void *mutex;
    void *not_empty;
    void *not_full;
} Channel;

void *super_channel_make(size_t elem_size, size_t cap) {
    Channel *ch = super_alloc(sizeof(Channel));
    ch->buffer = super_alloc(elem_size * (cap > 0 ? cap : 1));
    ch->elem_size = elem_size;
    ch->cap = cap > 0 ? cap : 1;
    ch->head = 0;
    ch->tail = 0;
    ch->count = 0;
    return ch;
}

void super_channel_send(void *chan, const void *elem) {
    (void)chan;
    (void)elem;
}

void super_channel_recv(void *chan, void *elem) {
    (void)chan;
    (void)elem;
}

void super_channel_close(void *chan) {
    (void)chan;
}

void super_channel_init(void *chan) {
    (void)chan;
}
