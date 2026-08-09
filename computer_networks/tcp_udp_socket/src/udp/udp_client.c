// UDP 客户端：握手后输入一行发送一行，并显示服务器回显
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
    uint32_t id = 1;
    char *line = NULL;
    size_t cap = 0;
    int fd;

    if (argc < 2 || server_address(argv[1], port, &server) == -1) {
        fprintf(stderr, "用法：%s <服务器IP> [端口]\n", argv[0]);
        return 1;
    }
    fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd == -1 || udp_connect(fd, &server) == -1) {
        die("握手失败");
    }
    printf("会话已建立。输入消息发送，/quit 正常断开，Ctrl+C 异常断开。\n");

    while (getline(&line, &cap, stdin) > 0) {
        char *reply;
        size_t len = strlen(line), reply_len;

        if (len > 0 && line[len - 1] == '\n') {
            line[--len] = '\0';
        }
        if (strcmp(line, "/quit") == 0) {
            udp_close(fd);
            break;
        }
        if (udp_send(fd, line, len, id++) == -1) {
            perror("发送失败");
            break;
        }
        if (udp_recv(fd, &reply, &reply_len) != 1) {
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
