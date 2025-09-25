// userspace/vts/fifo.c
#include "fifo.h"
#include <stdlib.h>
#include <string.h>

int fifo_init(spsc_fifo_t *q, size_t cap) {
    q->buf = (char*)malloc(cap);
    if (!q->buf) return -1;
    q->cap = cap;
    atomic_store(&q->head, 0);
    atomic_store(&q->tail, 0);
    return 0;
}
void fifo_free(spsc_fifo_t *q) {
    if (q->buf) free(q->buf);
    q->buf = NULL; q->cap = 0;
}
static size_t space_free(spsc_fifo_t *q, size_t h, size_t t) {
    if (t >= h) return q->cap - (t - h) - 1;
    return (h - t) - 1;
}
size_t fifo_write(spsc_fifo_t *q, const char *data, size_t len) {
    size_t h = atomic_load(&q->head);
    size_t t = atomic_load(&q->tail);
    size_t free = space_free(q, h, t);
    if (len > free) len = free;
    for (size_t i = 0; i < len; ++i) {
        q->buf[t] = data[i];
        t = (t + 1) % q->cap;
    }
    atomic_store(&q->tail, t);
    return len;
}
size_t fifo_read(spsc_fifo_t *q, char *out, size_t maxlen) {
    size_t h = atomic_load(&q->head);
    size_t t = atomic_load(&q->tail);
    size_t avail = (t >= h) ? (t - h) : (q->cap - (h - t));
    if (maxlen > avail) maxlen = avail;
    for (size_t i = 0; i < maxlen; ++i) {
        out[i] = q->buf[h];
        h = (h + 1) % q->cap;
    }
    atomic_store(&q->head, h);
    return maxlen;
}
