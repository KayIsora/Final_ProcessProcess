// userspace/vts/cli_handler.c
#define _GNU_SOURCE
#include "room.h"
#include "log.h"
#include "config.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <ctype.h>

/* ------------ helpers ------------ */

static void lowercpy(char *dst, size_t n, const char *src){
    size_t i=0; for (; src[i] && i+1<n; ++i) dst[i] = (char)tolower((unsigned char)src[i]);
    dst[i]='\0';
}

static int parse_kind_token(const char *tok, room_kind_t *out) {
    if (!tok) return -1;
    char s[64]; lowercpy(s, sizeof(s), tok);
    if (!strcmp(s,"cpu-room") || !strcmp(s,"cpu"))                 { *out=ROOM_CPU; return 0; }
    if (!strcmp(s,"memory-room") || !strcmp(s,"mem") || !strcmp(s,"memory"))
                                                                  { *out=ROOM_MEM; return 0; }
    if (!strcmp(s,"inf-stats-room") || !strcmp(s,"net") || !strcmp(s,"inf"))
                                                                  { *out=ROOM_NET; return 0; }
    if (!strcmp(s,"io-room") || !strcmp(s,"io") || !strcmp(s,"disk") || !strcmp(s,"storage"))
                                                                  { *out=ROOM_IO;  return 0; }
    return -1;
}

static room_t* find_room(vts_cfg_t *cfg, const char *name) {
    for (int i=0;i<cfg->nrooms;i++)
        if (strcmp(cfg->rooms[i].name, name)==0) return &cfg->rooms[i];
    return NULL;
}

static room_t* find_room_by_kind(vts_cfg_t *cfg, room_kind_t k) {
    for (int i=0;i<cfg->nrooms;i++)
        if (cfg->rooms[i].kind == k) return &cfg->rooms[i];
    return NULL;
}

static int kind_count(vts_cfg_t *cfg, room_kind_t k) {
    int c=0; for (int i=0;i<cfg->nrooms;i++) if (cfg->rooms[i].kind==k) c++; return c;
}

static const char* kind_prefix(room_kind_t k){
    return (k==ROOM_CPU)?"cpu":(k==ROOM_MEM)?"mem":(k==ROOM_NET)?"net":"io";
}

static int is_number(const char *s){
    if (!s || !*s) return 0;
    for (const char *p=s; *p; ++p) if (!isdigit((unsigned char)*p)) return 0;
    return 1;
}

/* ------------ main command handler ------------ */

void handle_command(vts_cfg_t *cfg, const char *cmd, char *buf, size_t nbuf)
{
    char op[32]={0}, a1[64]={0}, a2[64]={0};
    int argc = sscanf(cmd, "%31s %63s %63s", op, a1, a2);
    for (char *p=op; *p; ++p) *p=(char)tolower((unsigned char)*p);

    if (argc<=0 || !strcmp(op,"help")) {
        snprintf(buf, nbuf,
            "OK\n"
            "help: show all supported cmd and command details\n"
            "Create: system-monitor create {cpu-room | memory-room | inf-stats-room | io-room} [interval]\n"
            "Start:  system-monitor start  {cpu-room | memory-room | inf-stats-room | io-room | <room>} [interval]\n"
            "Edit:   system-monitor edit   {cpu-room | memory-room | inf-stats-room | io-room | <room>} <interval>\n"
            "Stop:   system-monitor stop   {cpu-room | memory-room | inf-stats-room | io-room | <room>}\n"
            "Delete: system-monitor delete {cpu-room | memory-room | inf-stats-room | io-room | <room>}\n"
            "Show:   system-monitor show   [{cpu-room | memory-room | inf-stats-room | io-room | <room>}]\n");
        return;
    }

    /* SHOW */
    if (!strcmp(op,"show")) {
        if (argc==1) {
            int w = snprintf(buf, nbuf, "OK rooms=%d\n", cfg->nrooms);
            for (int i=0;i<cfg->nrooms;i++) {
                room_t *r = &cfg->rooms[i];
                w += snprintf(buf+w, nbuf-w, "%s kind=%s running=%d interval=%d\n",
                              r->name, room_kind_str(r->kind), r->running?1:0, r->interval_ms);
            }
            return;
        } else {
            room_t *r = find_room(cfg, a1);
            if (!r) { room_kind_t k; if (parse_kind_token(a1,&k)==0) r = find_room_by_kind(cfg,k); }
            if (!r) { snprintf(buf, nbuf, "ERR no-room\n"); return; }
            char line[256];
            if (room_read_cached_line(r, line, sizeof(line))==0)
                snprintf(buf, nbuf, "OK %s", line);
            else
                snprintf(buf, nbuf, "ERR read-fail\n");
            return;
        }
    }

    /* CREATE kind [interval] */
    if (!strcmp(op,"create")) {
        if (argc<2) { snprintf(buf, nbuf, "ERR usage\n"); return; }
        if (cfg->nrooms >= 8) { snprintf(buf, nbuf, "ERR full\n"); return; }
        room_kind_t k; if (parse_kind_token(a1,&k)!=0) { snprintf(buf, nbuf, "ERR kind\n"); return; }
        int itv = (argc>=3 && is_number(a2)) ? atoi(a2) : 200;
        if (itv<=0) itv=200;

        room_t *r = &cfg->rooms[cfg->nrooms++];
        memset(r,0,sizeof(*r));
        int idx = kind_count(cfg,k);
        snprintf(r->name, sizeof(r->name), "%s%d", kind_prefix(k), idx);
        r->kind = k; r->interval_ms = itv; r->running=false;
        snprintf(buf, nbuf, "OK created %s\n", r->name);
        return;
    }

    /* START target [interval] */
    if (!strcmp(op,"start")) {
        if (argc<2) { snprintf(buf, nbuf, "ERR usage\n"); return; }
        room_t *r = find_room(cfg, a1);
        if (!r) { room_kind_t k; if (parse_kind_token(a1,&k)==0) r = find_room_by_kind(cfg,k); }
        if (!r) { snprintf(buf, nbuf, "ERR no-room\n"); return; }
        if (argc>=3 && is_number(a2)) room_update_interval(r, atoi(a2));
        if (r->running) { snprintf(buf, nbuf, "OK already\n"); return; }
        if (room_start(r)==0) snprintf(buf, nbuf, "OK started\n");
        else snprintf(buf, nbuf, "ERR start-fail\n");
        return;
    }

    /* STOP target */
    if (!strcmp(op,"stop")) {
        if (argc<2) { snprintf(buf, nbuf, "ERR usage\n"); return; }
        room_t *r = find_room(cfg, a1);
        if (!r) { room_kind_t k; if (parse_kind_token(a1,&k)==0) r = find_room_by_kind(cfg,k); }
        if (!r) { snprintf(buf, nbuf, "ERR no-room\n"); return; }
        room_stop(r); snprintf(buf, nbuf, "OK stopped\n"); return;
    }

    /* EDIT target interval */
    if (!strcmp(op,"edit")) {
        if (argc<3 || !is_number(a2)) { snprintf(buf, nbuf, "ERR usage\n"); return; }
        room_t *r = find_room(cfg, a1);
        if (!r) { room_kind_t k; if (parse_kind_token(a1,&k)==0) r = find_room_by_kind(cfg,k); }
        if (!r) { snprintf(buf, nbuf, "ERR no-room\n"); return; }
        room_update_interval(r, atoi(a2));
        snprintf(buf, nbuf, "OK interval=%d\n", r->interval_ms); return;
    }

    /* DELETE target */
    if (!strcmp(op,"delete")) {
        if (argc<2) { snprintf(buf, nbuf, "ERR usage\n"); return; }
        room_t *r = find_room(cfg, a1);
        if (!r) { room_kind_t k; if (parse_kind_token(a1,&k)==0) r = find_room_by_kind(cfg,k); }
        if (!r) { snprintf(buf, nbuf, "ERR no-room\n"); return; }
        int idx = (int)(r - &cfg->rooms[0]);
        room_stop(r);
        for (int i=idx;i<cfg->nrooms-1;i++) cfg->rooms[i]=cfg->rooms[i+1];
        cfg->nrooms--;
        snprintf(buf, nbuf, "OK deleted\n"); return;
    }

    /* Unknown */
    snprintf(buf, nbuf, "ERR unknown\nTry: help\n");
}
