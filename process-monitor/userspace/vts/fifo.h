// userspace/vts/fifo.h
#pragma once
#include <stddef.h>
#include <stdatomic.h>

// SPSC ring buffer for small messages
typedef struct {
    char *buf;
    size_t cap;
    atomic_size_t head;
    atomic_size_t tail;
} spsc_fifo_t;

int  fifo_init(spsc_fifo_t *q, size_t cap);
void fifo_free(spsc_fifo_t *q);
size_t fifo_write(spsc_fifo_t *q, const char *data, size_t len);
size_t fifo_read(spsc_fifo_t *q, char *out, size_t maxlen);
