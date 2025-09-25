// userspace/vts/room.h (updated)
#pragma once
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>

typedef enum { ROOM_CPU=0, ROOM_MEM=1, ROOM_NET=2, ROOM_IO=3 } room_kind_t;

typedef struct {
    char       name[64];
    room_kind_t kind;
    int        interval_ms;
    bool       running;

    pthread_t  th;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    bool       stop_flag;

    /* cached last sampled line (human-readable) */
    char       last_line[256];

    /* CPU prev counters for usage calc */
    unsigned long long prev_cpu_total;
    unsigned long long prev_cpu_idle;
    bool       cpu_prev_valid;

    /* net prev counters (sum of interfaces) */
    unsigned long long prev_net_rx_bytes;
    unsigned long long prev_net_tx_bytes;
    unsigned long long net_prev_ts_ms;
    bool       net_prev_valid;

    /* io prev counters (sum read/write bytes) */
    unsigned long long prev_io_read_sectors;
    unsigned long long prev_io_write_sectors;
    unsigned long long io_prev_ts_ms;
    bool       io_prev_valid;
} room_t;

int  room_start(room_t *r);
int  room_stop(room_t *r);
void room_destroy(room_t *r);
void room_update_interval(room_t *r, int new_ms);   // <-- THÊM DÒNG NÀY

/* helper */
const char* room_kind_str(room_kind_t k);
int room_read_cached_line(room_t *r, char *out, size_t outsz); // return 0 on ok
