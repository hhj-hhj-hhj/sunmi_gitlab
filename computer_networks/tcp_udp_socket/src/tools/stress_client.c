// 压测客户端：同时建立多个连接，每个连接发一条消息并校验回显
#include "common.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

static struct sockaddr_in server;
static int use_tcp;
static size_t msg_size;

static void *worker(void *arg)
{
    int *ok = arg;
    char *msg = malloc(msg_size);
    char *reply = NULL;
    size_t reply_len = 0;
    int fd = socket(AF_INET, use_tcp ? SOCK_STREAM : SOCK_DGRAM, 0);

    if (msg == NULL || fd == -1) {
        free(msg);
        return NULL;
    }
    memset(msg, 'A', msg_size);
    if (use_tcp) {
        if (connect(fd, (struct sockaddr *)&server, sizeof(server)) == 0 &&
            tcp_send(fd, msg, msg_size) == 0 &&
            tcp_recv(fd, &reply, &reply_len) == 1) {
            *ok = reply_len == msg_size && memcmp(reply, msg, msg_size) == 0;
        }
    } else if (udp_connect(fd, &server) == 0 &&
               udp_send(fd, msg, msg_size, 1) == 0 &&
               udp_recv(fd, &reply, &reply_len) == 1) {
        *ok = reply_len == msg_size && memcmp(reply, msg, msg_size) == 0;
        udp_close(fd);
    }
    free(reply);
    free(msg);
    close(fd);
    return NULL;
}

int main(int argc, char **argv)
{
    pthread_t *tids;
    int *results;
    struct timespec t1, t2;
    long clients, success = 0, i;

    if (argc < 5) {
        fprintf(stderr, "用法：%s <tcp|udp> <服务器IP> <端口> <并发数> [消息字节数]\n",
                argv[0]);
        return 1;
    }
    use_tcp = strcmp(argv[1], "tcp") == 0;
    if (server_address(argv[2], arg_port(argc, argv, 3), &server) == -1) {
        fprintf(stderr, "地址无效：%s\n", argv[2]);
        return 1;
    }
    clients = atol(argv[4]);
    msg_size = argc > 5 ? (size_t)atol(argv[5]) : 1024;
    if (clients < 1 || msg_size < 1 || msg_size > MAX_MESSAGE) {
        fprintf(stderr, "并发数或消息大小无效\n");
        return 1;
    }

    tids = calloc((size_t)clients, sizeof(*tids));
    results = calloc((size_t)clients, sizeof(*results));
    if (tids == NULL || results == NULL) {
        die("calloc");
    }

    clock_gettime(CLOCK_MONOTONIC, &t1);
    for (i = 0; i < clients; i++) {
        if (pthread_create(&tids[i], NULL, worker, &results[i]) != 0) {
            tids[i] = 0;
        }
    }
    for (i = 0; i < clients; i++) {
        if (tids[i] != 0) {
            pthread_join(tids[i], NULL);
        }
        success += results[i];
    }
    clock_gettime(CLOCK_MONOTONIC, &t2);

    printf("协议：%s  并发数：%ld  消息大小：%zu 字节\n", argv[1], clients, msg_size);
    printf("成功：%ld  失败：%ld  用时：%.3f 秒\n", success, clients - success,
           (double)(t2.tv_sec - t1.tv_sec) + (double)(t2.tv_nsec - t1.tv_nsec) / 1e9);
    free(tids);
    free(results);
    return success == clients ? 0 : 1;
}
