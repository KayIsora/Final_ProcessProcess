// userspace/vts/vts_main.c
#define _GNU_SOURCE
#include "config.h"
#include "room.h"
#include "log.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/select.h>

void handle_command(vts_cfg_t *cfg, const char *cmd, char *buf, size_t nbuf); // from cli_handler.c

static volatile int g_running = 1;
static void on_sigint(int s){ (void)s; g_running = 0; }

static int start_tcp_server(int port)
{
    int s = socket(AF_INET, SOCK_STREAM, 0);
    int yes=1; setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_ANY); a.sin_port = htons(port);
    if (bind(s, (struct sockaddr*)&a, sizeof(a))<0) return -1;
    if (listen(s, 8)<0) return -1;
    return s;
}

static int start_udp_socket(int port)
{
    int s = socket(AF_INET, SOCK_DGRAM, 0);
    int yes=1; setsockopt(s,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_ANY); a.sin_port = htons(port);
    if (bind(s, (struct sockaddr*)&a, sizeof(a))<0) return -1;
    return s;
}

int main(int argc, char **argv)
{
    const char *xml = (argc>1) ? argv[1] : "vts_config.xml";
    vts_cfg_t cfg;

    if (cfg_load(xml, &cfg)!=0) {
        fprintf(stderr, "Cannot load %s\n", xml);
        return 1;
    }

    if (log_init("logs/vts.log", 64*1024, 2)!=0) {
        fprintf(stderr, "Cannot open log\n");
        return 1;
    }
    log_info("VTS starting tcp=%d udp=%d", cfg.tcp_port, cfg.udp_port);

    /* Autostart rooms from config (stopped by default to respect CLI control).
       Nếu muốn tự chạy ngay, gọi room_start(&cfg.rooms[i]) tại đây. */

    signal(SIGINT, on_sigint);
    signal(SIGTERM, on_sigint);

    int ls = start_tcp_server(cfg.tcp_port);
    int us = start_udp_socket(cfg.udp_port);
    if (ls<0 || us<0) { log_err("socket error"); return 2; }

    while (g_running) {
        fd_set rf; FD_ZERO(&rf);
        FD_SET(ls, &rf); int maxfd = ls;
        FD_SET(us, &rf); if (us>maxfd) maxfd = us;

        struct timeval tv = { .tv_sec = 1, .tv_usec = 0 };
        int n = select(maxfd+1, &rf, NULL, NULL, &tv);
        if (n < 0) {
            if (errno == EINTR) continue;
            log_err("select: %s", strerror(errno));
            break;
        }
        if (n == 0) continue;

        if (FD_ISSET(ls,&rf)) {
            int cs = accept(ls, NULL, NULL);
            if (cs>=0) {
                char buf[512]={0};
                ssize_t r = recv(cs, buf, sizeof(buf)-1, 0);
                if (r>0) {
                    buf[r] = 0;
                    char out[1024]; handle_command(&cfg, buf, out, sizeof(out));
                    send(cs, out, strlen(out), 0);
                }
                close(cs);
            }
        }
        if (FD_ISSET(us,&rf)) {
            char buf[512]; struct sockaddr_in cli; socklen_t sl=sizeof(cli);
            ssize_t r = recvfrom(us, buf, sizeof(buf)-1, 0, (struct sockaddr*)&cli, &sl);
            if (r>0) {
                buf[r]=0; char out[1024]; handle_command(&cfg, buf, out, sizeof(out));
                sendto(us, out, strlen(out), 0, (struct sockaddr*)&cli, sl);
            }
        }
    }

    /* Graceful shutdown */
    for (int i=0;i<cfg.nrooms;i++) room_stop(&cfg.rooms[i]);
    log_info("VTS exit");
    log_close();
    close(ls); close(us);
    return 0;
}
