// userspace/vts/room.c (sampling real system metrics)
#define _GNU_SOURCE
#include "room.h"
#include "log.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <stdlib.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <errno.h>

/* -------- time helper -------- */
static unsigned long long now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned long long)ts.tv_sec * 1000ULL + (ts.tv_nsec / 1000000ULL);
}

/* ===================== CPU ===================== */
/* /proc/stat: cpu  user nice system idle iowait irq softirq steal ... */
static int sample_cpu(room_t *r, char *out, size_t outsz) {
    FILE *f = fopen("/proc/stat","r");
    if (!f) return -1;
    char buf[512];
    if (!fgets(buf, sizeof(buf), f)) { fclose(f); return -1; }
    fclose(f);

    unsigned long long user=0, nice=0, system=0, idle=0, iowait=0, irq=0, softirq=0, steal=0;
    int rc = sscanf(buf, "cpu  %llu %llu %llu %llu %llu %llu %llu %llu",
                    &user, &nice, &system, &idle, &iowait, &irq, &softirq, &steal);
    if (rc < 4) return -1;

    unsigned long long idle_all = idle + (rc>=5 ? iowait : 0);
    unsigned long long total = user + nice + system + idle + iowait + irq + softirq + steal;

    if (!r->cpu_prev_valid) {
        r->prev_cpu_total = total;
        r->prev_cpu_idle  = idle_all;
        r->cpu_prev_valid = true;
        snprintf(out, outsz, "cpu.usage=0 ts=%llu\n", now_ms());
        return 0;
    }

    unsigned long long dt_total = total     - r->prev_cpu_total;
    unsigned long long dt_idle  = idle_all  - r->prev_cpu_idle;
    r->prev_cpu_total = total;
    r->prev_cpu_idle  = idle_all;

    unsigned int usage = 0;
    if (dt_total > 0) usage = (unsigned int)((dt_total - dt_idle) * 100ULL / dt_total);
    snprintf(out, outsz, "cpu.usage=%u ts=%llu\n", usage, now_ms());
    return 0;
}

/* ===================== MEM ===================== */
/* /proc/meminfo: MemTotal, MemAvailable */
static int sample_mem(room_t *r, char *out, size_t outsz) {
    (void)r;
    FILE *f = fopen("/proc/meminfo","r");
    if (!f) return -1;
    char line[256];
    unsigned long long memtotal_kb = 0, memavail_kb = 0;
    while (fgets(line, sizeof(line), f)) {
        if (!memtotal_kb)  (void)sscanf(line, "MemTotal: %llu kB", &memtotal_kb);
        if (!memavail_kb)  (void)sscanf(line, "MemAvailable: %llu kB", &memavail_kb);
        if (memtotal_kb && memavail_kb) break;
    }
    fclose(f);
    if (!memtotal_kb) return -1;

    unsigned long long used_mb  = (memtotal_kb - memavail_kb) / 1024ULL;
    unsigned long long total_mb = memtotal_kb / 1024ULL;
    snprintf(out, outsz, "mem.used_mb=%llu mem.total_mb=%llu ts=%llu\n",
             used_mb, total_mb, now_ms());
    return 0;
}

/* ===================== NET ===================== */
/* Sum rx/tx bytes across /sys/class/net/* (skip lo); compute kB/s by delta/time */
static unsigned long long read_ull_from_file(const char *path) {
    FILE *f = fopen(path,"r");
    if (!f) return 0;
    unsigned long long v = 0;
    (void)fscanf(f, "%llu", &v);
    fclose(f);
    return v;
}

static int sample_net(room_t *r, char *out, size_t outsz) {
    struct dirent *de;
    DIR *d = opendir("/sys/class/net");
    if (!d) return -1;

    unsigned long long sum_rx = 0, sum_tx = 0;
    while ((de = readdir(d)) != NULL) {
        const char *ifname = de->d_name;
        if (ifname[0] == '.') continue;
        if (strcmp(ifname, "lo") == 0) continue;
        char p1[512], p2[512];
        snprintf(p1, sizeof(p1), "/sys/class/net/%s/statistics/rx_bytes", ifname);
        snprintf(p2, sizeof(p2), "/sys/class/net/%s/statistics/tx_bytes", ifname);
        sum_rx += read_ull_from_file(p1);
        sum_tx += read_ull_from_file(p2);
    }
    closedir(d);

    unsigned long long now = now_ms();
    if (!r->net_prev_valid) {
        r->prev_net_rx_bytes = sum_rx;
        r->prev_net_tx_bytes = sum_tx;
        r->net_prev_ts_ms    = now;
        r->net_prev_valid    = true;
        snprintf(out, outsz, "net.tx_kbps=0 net.rx_kbps=0 ts=%llu\n", now);
        return 0;
    }

    unsigned long long dt_ms = (now - r->net_prev_ts_ms);
    unsigned long long drx   = (sum_rx - r->prev_net_rx_bytes);
    unsigned long long dtx   = (sum_tx - r->prev_net_tx_bytes);
    r->prev_net_rx_bytes = sum_rx;
    r->prev_net_tx_bytes = sum_tx;
    r->net_prev_ts_ms    = now;

    unsigned long long rx_kbps = 0, tx_kbps = 0;
    if (dt_ms > 0) {
        rx_kbps = (drx * 1000ULL) / dt_ms / 1024ULL;
        tx_kbps = (dtx * 1000ULL) / dt_ms / 1024ULL;
    }
    snprintf(out, outsz, "net.tx_kbps=%llu net.rx_kbps=%llu ts=%llu\n",
             tx_kbps, rx_kbps, now);
    return 0;
}

/* ===================== IO ===================== */
/* /proc/diskstats: sum sectors read/written of non-ram/loop devices; convert to kB/s */
static int sample_io(room_t *r, char *out, size_t outsz) {
    FILE *f = fopen("/proc/diskstats","r");
    if (!f) return -1;

    char line[512], name[64];
    unsigned long long read_sectors_sum = 0, write_sectors_sum = 0;

    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, " %*d %*d %63s", name) != 1) continue;
        if (!strncmp(name, "loop", 4)) continue;
        if (!strncmp(name, "ram", 3))  continue;

        /* tokens after device name (fields layout per kernel; here we use common mapping):
           reads_completed(0) reads_merged(1) sectors_read(2) ms_read(3)
           writes_completed(4) writes_merged(5) sectors_written(6) ...
        */
        char *cpy = strdup(line);
        if (!cpy) continue;
        unsigned long long vals[20]; memset(vals, 0, sizeof(vals));
        int idx = 0;
        for (char *tok = strtok(cpy, " \t\n"); tok; tok = strtok(NULL, " \t\n")) {
            /* store numeric tokens after the 3 fixed tokens: major minor name */
            if (idx >= 3) {
                int pos = idx - 3;
                if (pos < 20) vals[pos] = strtoull(tok, NULL, 10);
            }
            idx++;
        }
        free(cpy);

        read_sectors_sum  += vals[2]; /* sectors_read */
        write_sectors_sum += vals[6]; /* sectors_written */
    }
    fclose(f);

    unsigned long long now = now_ms();
    if (!r->io_prev_valid) {
        r->prev_io_read_sectors  = read_sectors_sum;
        r->prev_io_write_sectors = write_sectors_sum;
        r->io_prev_ts_ms         = now;
        r->io_prev_valid         = true;
        snprintf(out, outsz, "io.read_kbps=0 io.write_kbps=0 ts=%llu\n", now);
        return 0;
    }

    unsigned long long dr    = read_sectors_sum  - r->prev_io_read_sectors;
    unsigned long long dw    = write_sectors_sum - r->prev_io_write_sectors;
    unsigned long long dt_ms = now - r->io_prev_ts_ms;

    r->prev_io_read_sectors  = read_sectors_sum;
    r->prev_io_write_sectors = write_sectors_sum;
    r->io_prev_ts_ms         = now;

    unsigned long long read_kbps = 0, write_kbps = 0;
    if (dt_ms > 0) {
        /* 1 sector ~ 512 bytes */
        read_kbps  = (dr * 512ULL * 1000ULL) / dt_ms / 1024ULL;
        write_kbps = (dw * 512ULL * 1000ULL) / dt_ms / 1024ULL;
    }
    snprintf(out, outsz, "io.read_kbps=%llu io.write_kbps=%llu ts=%llu\n",
             read_kbps, write_kbps, now);
    return 0;
}

/* ===================== sampling wrapper ===================== */
static int sample_once(room_t *r, char *out, size_t outsz) {
    if (!out || outsz == 0) return -1;
    switch (r->kind) {
        case ROOM_CPU: return sample_cpu(r, out, outsz);
        case ROOM_MEM: return sample_mem(r, out, outsz);
        case ROOM_NET: return sample_net(r, out, outsz);
        case ROOM_IO:  return sample_io(r, out, outsz);
        default: return -1;
    }
}

/* ===================== cache line ===================== */
static void update_cached_line(room_t *r, const char *line) {
    pthread_mutex_lock(&r->mu);
    strncpy(r->last_line, line, sizeof(r->last_line)-1);
    r->last_line[sizeof(r->last_line)-1] = '\0';
    pthread_mutex_unlock(&r->mu);
}

/* ===================== thread ===================== */
static void* room_thread(void *arg)
{
    room_t *r = (room_t*)arg;
    char line[256];

    log_info("[ROOM %s] started interval=%dms", r->name, r->interval_ms);

    while (1) {
        pthread_mutex_lock(&r->mu);
        if (r->stop_flag) { pthread_mutex_unlock(&r->mu); break; }
        pthread_mutex_unlock(&r->mu);

        if (sample_once(r, line, sizeof(line)) == 0) {
            update_cached_line(r, line);
            log_data("[ROOM %s] %s", r->name, line);
        } else {
            log_warn("[ROOM %s] sample error", r->name);
        }

        usleep(r->interval_ms * 1000);
    }

    log_info("[ROOM %s] stopped", r->name);
    return NULL;
}

/* ===================== API ===================== */
int room_start(room_t *r)
{
    if (r->running) return 0;
    r->stop_flag = false;
    pthread_mutex_init(&r->mu, NULL);
    pthread_cond_init(&r->cv, NULL);
    r->cpu_prev_valid = r->net_prev_valid = r->io_prev_valid = false;
    r->last_line[0] = '\0';
    if (pthread_create(&r->th, NULL, room_thread, r) != 0) return -1;
    r->running = true;
    return 0;
}

int room_stop(room_t *r)
{
    if (!r->running) return 0;
    pthread_mutex_lock(&r->mu);
    r->stop_flag = true;
    pthread_mutex_unlock(&r->mu);
    pthread_join(r->th, NULL);
    pthread_mutex_destroy(&r->mu);
    pthread_cond_destroy(&r->cv);
    r->running = false;
    return 0;
}

void room_destroy(room_t *r)
{
    (void)room_stop(r);
}

int room_read_cached_line(room_t *r, char *out, size_t outsz)
{
    pthread_mutex_lock(&r->mu);
    if (r->last_line[0] == '\0') { pthread_mutex_unlock(&r->mu); return -1; }
    strncpy(out, r->last_line, outsz-1);
    out[outsz-1] = '\0';
    pthread_mutex_unlock(&r->mu);
    return 0;
}

void room_update_interval(room_t *r, int new_ms)
{
    if (new_ms <= 0) new_ms = 200;
    pthread_mutex_lock(&r->mu);
    r->interval_ms = new_ms;
    /* reset delta states for next sample */
    r->cpu_prev_valid = false;
    r->net_prev_valid = false;
    r->io_prev_valid  = false;
    pthread_mutex_unlock(&r->mu);
    log_info("[ROOM %s] interval updated to %dms", r->name, new_ms);
}

/* ===================== misc ===================== */
const char* room_kind_str(room_kind_t k) {
    switch (k) {
        case ROOM_CPU: return "cpu-room";
        case ROOM_MEM: return "memory-room";
        case ROOM_NET: return "inf-stats-room";
        case ROOM_IO:  return "io-room";
        default: return "unknown";
    }
}
