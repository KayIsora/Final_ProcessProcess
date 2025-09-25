// userspace/vts/log.c
#define _GNU_SOURCE
#include "log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <unistd.h>

static FILE *g_fp;
static char  g_path[256];
static size_t g_rotate;
static int g_keep;

static void rotate_if_needed()
{
    if (!g_fp) return;
    long pos = ftell(g_fp);
    if (pos < 0) return;
    if ((size_t)pos < g_rotate) return;

    fclose(g_fp);

    // Xoay: .log.<keep> -> xóa; .log.(i) -> .log.(i+1); .log -> .log.1
    char oldp[300], newp[300];
    for (int i = g_keep; i >= 1; --i) {
        snprintf(oldp, sizeof(oldp), "%s.%d", g_path, i);
        snprintf(newp, sizeof(newp), "%s.%d", g_path, i+1);
        if (access(oldp, F_OK) == 0) {
            if (i == g_keep) unlink(oldp);
            else rename(oldp, newp);
        }
    }
    // base -> .1
    snprintf(newp, sizeof(newp), "%s.1", g_path);
    rename(g_path, newp);

    g_fp = fopen(g_path, "a");
}


int log_init(const char *path, size_t rotate_bytes, int keep)
{
    strncpy(g_path, path, sizeof(g_path)-1);
    g_rotate = rotate_bytes ? rotate_bytes : 64*1024;
    g_keep = keep ? keep : 2;

    char dir[256];
    strncpy(dir, path, sizeof(dir)-1);
    char *slash = strrchr(dir, '/');
    if (slash) { *slash = 0; mkdir(dir, 0755); }

    g_fp = fopen(path, "a");
    return g_fp ? 0 : -1;
}

void log_close(void)
{
    if (g_fp) fclose(g_fp);
    g_fp = NULL;
}

static void now_str(char *buf, size_t n)
{
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(buf, n, "%Y-%m-%d %H:%M:%S", &tm);
}

void log_raw(const char *lvl, const char *fmt, ...)
{
    if (!g_fp) return;
    char ts[32]; now_str(ts, sizeof(ts));

    va_list ap;
    va_start(ap, fmt);
    fprintf(g_fp, "[%s] %s ", lvl, ts);
    vfprintf(g_fp, fmt, ap);
    if (fmt[0] && fmt[strlen(fmt)-1] != '\n') fputc('\n', g_fp);
    va_end(ap);
    fflush(g_fp);

    rotate_if_needed();
}
