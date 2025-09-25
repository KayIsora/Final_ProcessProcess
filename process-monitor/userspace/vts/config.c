// userspace/vts/config.c
#include "config.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

static int parse_kind(const char *s, room_kind_t *k)
{
    if (!s) return -1;
    if (strcmp(s, "cpu") == 0) *k = ROOM_CPU;
    else if (strcmp(s, "mem") == 0) *k = ROOM_MEM;
    else if (strcmp(s, "net") == 0) *k = ROOM_NET;
    else return -1;
    return 0;
}

/* XML tối giản:
<vts tcp="9000" udp="9001">
  <room name="cpu0" kind="cpu" interval_ms="200"/>
  <room name="mem0" kind="mem" interval_ms="300"/>
</vts>
*/
int cfg_load(const char *xml_path, vts_cfg_t *out)
{
    memset(out, 0, sizeof(*out));
    out->tcp_port = 9000;
    out->udp_port = 9001;

    FILE *f = fopen(xml_path, "r");
    if (!f) return -1;

    char line[256];
    while (fgets(line, sizeof(line), f)) {
        int tcp, udp;
        if (sscanf(line, " <vts tcp=\"%d\" udp=\"%d\">", &tcp, &udp) == 2) {
            out->tcp_port = tcp; out->udp_port = udp;
            continue;
        }
        char name[64], kind[16]; int itv;
        if (sscanf(line, " <room name=\"%63[^\"]\" kind=\"%15[^\"]\" interval_ms=\"%d\"/>",
                   name, kind, &itv) == 3) {
            if (out->nrooms >= 8) continue;
            room_t *r = &out->rooms[out->nrooms++];
            memset(r, 0, sizeof(*r));
            strncpy(r->name, name, sizeof(r->name)-1);
            room_kind_t k; if (parse_kind(kind, &k) != 0) continue;
            r->kind = k;
            r->interval_ms = itv;
            r->running = false;
        }
    }
    fclose(f);
    return 0;
}
