// TCP 服务器：每个连接交给一个线程处理
#include "common.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

struct client {
    int fd;
    struct sockaddr_in addr;
};

static void *worker(void *arg)
{
    struct client *c = arg;

    tcp_echo(c->fd, &c->addr);
    close(c->fd);
    free(c);
    return NULL;
}

int main(int argc, char **argv)
{
    uint16_t port = arg_port(argc, argv, 1);
    int listen_fd = server_socket(SOCK_STREAM, port);

    printf("TCP 多线程服务器监听 0.0.0.0:%u\n", port);
    while (1) {
        struct client *c = malloc(sizeof(*c));
        socklen_t len = sizeof(c->addr);
        pthread_t tid;

        if (c == NULL) {
            continue;
        }
        c->fd = accept(listen_fd, (struct sockaddr *)&c->addr, &len);
        if (c->fd == -1) {
            free(c);
            continue;
        }
        if (pthread_create(&tid, NULL, worker, c) != 0) {
            perror("pthread_create");
            close(c->fd);
            free(c);
            continue;
        }
        pthread_detach(tid);
    }
}
