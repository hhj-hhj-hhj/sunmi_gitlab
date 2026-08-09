// TCP 客户端：输入一行发送一行，并显示服务器回显
#include "common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    struct sockaddr_in server;
    uint16_t port = arg_port(argc, argv, 2);
    char *line = NULL;
    size_t cap = 0;
    int fd;

    if (argc < 2 || server_address(argv[1], port, &server) == -1) {
        fprintf(stderr, "用法：%s <服务器IP> [端口]\n", argv[0]);
        return 1;
    }
    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd == -1 || connect(fd, (struct sockaddr *)&server, sizeof(server)) == -1) {
        die("连接失败");
    }
    printf("已连接。输入消息发送，/quit 正常断开，/abort 异常断开。\n");

    while (getline(&line, &cap, stdin) > 0) {
        char *reply;
        size_t len = strlen(line), reply_len;

        if (len > 0 && line[len - 1] == '\n') {
            line[--len] = '\0';
        }
        if (strcmp(line, "/quit") == 0) {
            break;
        }
        if (strcmp(line, "/abort") == 0) {
            // SO_LINGER 超时为 0，close 时直接发 RST
            struct linger lg = {1, 0};
            setsockopt(fd, SOL_SOCKET, SO_LINGER, &lg, sizeof(lg));
            break;
        }
        if (tcp_send(fd, line, len) == -1) {
            perror("发送失败");
            break;
        }
        if (tcp_recv(fd, &reply, &reply_len) != 1) {
            perror("接收失败");
            break;
        }
        show_message("服务器回显", reply, reply_len);
        free(reply);
    }

    free(line);
    close(fd);
    return 0;
}
