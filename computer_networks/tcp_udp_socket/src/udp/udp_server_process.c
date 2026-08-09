// UDP 服务器：每个客户端会话交给一个子进程处理
#include "common.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    uint16_t port = arg_port(argc, argv, 1);
    int listen_fd;

    signal(SIGCHLD, SIG_IGN); // 交给系统回收子进程
    listen_fd = server_socket(SOCK_DGRAM, port);
    printf("UDP 多进程服务器监听 0.0.0.0:%u\n", port);

    while (1) {
        struct sockaddr_in addr;
        uint16_t session_port;
        int fd;

        if (udp_wait_hello(listen_fd, &addr) == -1) {
            continue;
        }
        fd = udp_open_session(&addr, &session_port);
        if (fd == -1 || udp_send_ready(listen_fd, &addr, session_port) == -1) {
            perror("建立会话失败");
            if (fd != -1) {
                close(fd);
            }
            continue;
        }
        if (fork() == 0) {
            close(listen_fd);
            udp_echo(fd, &addr);
            close(fd);
            return 0;
        }
        close(fd);
    }
}
