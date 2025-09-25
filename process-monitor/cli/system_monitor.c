// cli/system_monitor.c
// Simple CLI client for VTS daemon
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>

static void usage(void)
{
    printf("Usage: system-monitor <command> [args]\n");
    printf("Commands:\n");
    printf("  help: show all supported cmd and command details\n\n");
    printf("  Create: system-monitor create {cpu-room | memory-room | inf-stats-room | io-room} [interval]\n");
    printf("  Start:  system-monitor start  {cpu-room | memory-room | inf-stats-room | io-room | <room>} [interval]\n");
    printf("  Edit:   system-monitor edit   {cpu-room | memory-room | inf-stats-room | io-room | <room>} <interval>\n");
    printf("  Stop:   system-monitor stop   {cpu-room | memory-room | inf-stats-room | io-room | <room>}\n");
    printf("  Delete: system-monitor delete {cpu-room | memory-room | inf-stats-room | io-room | <room>}\n");
    printf("  Show:   system-monitor show   [{cpu-room | memory-room | inf-stats-room | io-room | <room>}]\n");
}

static int send_cmd(const char *host, int port, const char *cmd)
{
    int s = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) { perror("socket"); return -1; }

    struct sockaddr_in a; memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET; a.sin_port = htons(port);
    if (inet_pton(AF_INET, host, &a.sin_addr) <= 0) {
        perror("inet_pton"); close(s); return -1;
    }
    if (connect(s, (struct sockaddr*)&a, sizeof(a)) < 0) {
        perror("connect"); close(s); return -1;
    }

    size_t len = strlen(cmd);
    if (send(s, cmd, len, 0) != (ssize_t)len) {
        perror("send"); close(s); return -1;
    }

    char buf[2048];
    int n = recv(s, buf, sizeof(buf)-1, 0);
    if (n > 0) {
        buf[n] = 0;
        fputs(buf, stdout);
    } else {
        puts("no response");
    }
    close(s);
    return 0;
}

int main(int argc, char **argv)
{
    const char *host = "127.0.0.1";
    int port = 9000;

    if (argc < 2) { usage(); return 1; }
    if (strcmp(argv[1], "help") == 0) { usage(); return 0; }

    // Flatten user args to a single command line for server
    char cmd[512]; cmd[0] = '\0';
    for (int i = 1; i < argc; ++i) {
        size_t cur = strlen(cmd);
        size_t left = sizeof(cmd) - cur - 2;
        if (left == 0) break;
        strncat(cmd, argv[i], left);
        strncat(cmd, " ", left);
    }
    strncat(cmd, "\n", sizeof(cmd) - strlen(cmd) - 1);

    return send_cmd(host, port, cmd);
}
