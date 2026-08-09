// UDP 服务器：每个客户端会话交给一个线程处理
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

    udp_echo(c->fd, &c->addr);
    close(c->fd);
    free(c);
    return NULL;
}

int main(int argc, char **argv)
{
    uint16_t port = arg_port(argc, argv, 1);
    int listen_fd = server_socket(SOCK_DGRAM, port);

    printf("UDP 多线程服务器监听 0.0.0.0:%u\n", port);
    while (1) {
        struct client *c = malloc(sizeof(*c));
        uint16_t session_port;
        pthread_t tid;

        if (c == NULL) {
            continue;
        }
        if (udp_wait_hello(listen_fd, &c->addr) == -1) {
            free(c);
            continue;
        }
        c->fd = udp_open_session(&c->addr, &session_port);
        if (c->fd == -1 || udp_send_ready(listen_fd, &c->addr, session_port) == -1) {
            perror("建立会话失败");
            if (c->fd != -1) {
                close(c->fd);
            }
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
