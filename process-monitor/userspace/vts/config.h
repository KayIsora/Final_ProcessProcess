// userspace/vts/config.h
#pragma once
#include "room.h"

typedef struct {
    room_t rooms[8];
    int    nrooms;
    int    tcp_port;
    int    udp_port;
} vts_cfg_t;

int  cfg_load(const char *xml_path, vts_cfg_t *out); // return 0 ok
