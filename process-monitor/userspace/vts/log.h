// userspace/vts/log.h
#pragma once
#include <stdarg.h>
#include <stddef.h>

int  log_init(const char *path, size_t rotate_bytes, int keep);
void log_close(void);
void log_raw(const char *lvl, const char *fmt, ...);

#define log_info(fmt, ...) log_raw("INFO", fmt, ##__VA_ARGS__)
#define log_warn(fmt, ...) log_raw("WARN", fmt, ##__VA_ARGS__)
#define log_err(fmt, ...)  log_raw("ERR",  fmt, ##__VA_ARGS__)
#define log_data(fmt, ...) log_raw("DATA", fmt, ##__VA_ARGS__)
