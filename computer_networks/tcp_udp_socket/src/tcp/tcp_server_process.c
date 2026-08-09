// TCP 服务器：每个连接交给一个子进程处理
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
    listen_fd = server_socket(SOCK_STREAM, port);
    printf("TCP 多进程服务器监听 0.0.0.0:%u\n", port);

    while (1) {
        struct sockaddr_in addr;
        socklen_t len = sizeof(addr);
        int fd = accept(listen_fd, (struct sockaddr *)&addr, &len);

        if (fd == -1) {
            continue;
        }
        if (fork() == 0) {
            // 子进程不需要监听套接字，父进程不需要连接socket
            close(listen_fd);
            tcp_echo(fd, &addr);
            close(fd);
            return 0;
        }
        // 父进程不需要连接socket
        close(fd);
    }
}
