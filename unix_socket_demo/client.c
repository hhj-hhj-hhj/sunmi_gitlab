#include <stdio.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <stddef.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <signal.h>

#define SOCKET_PATH "./tmp/unix_socket.sock"
#define BUF_SIZE 256

static int cli_conn(const char *name);

int main() {
    // 忽略 SIGPIPE 信号
    signal(SIGPIPE, SIG_IGN);
    int fd = cli_conn(SOCKET_PATH);
    if(fd < 0) {
        return EXIT_FAILURE;
    }
    printf("已连接到 server。\n");
    printf("输入字符串，每行发送一次；输入 quit 退出 client。\n");
    char buffer[BUF_SIZE];
    while(1) {
        if(fgets(buffer, sizeof(buffer), stdin) == NULL) {
            break;
        }

        if(strcmp(buffer, "quit") == 0 || strcmp(buffer, "quit\n") == 0) {
            break;
        }

        if(strcmp(buffer, "\n") == 0) continue;

        int write_n = write(fd, buffer, strlen(buffer));
        if (write_n < 0) {
            perror("write");
            break;
        }
        if(write_n == 0) {
            printf("server disconnected\n");
            break;
        }
    }

    close(fd);
    printf("client 退出\n");
    return EXIT_SUCCESS;
}

static int cli_conn(const char *name)
{
    int fd, len, err;
    struct sockaddr_un sun;

    if (strlen(name) >= sizeof(sun.sun_path)) {
        errno = ENAMETOOLONG;
        perror("lenth of name");
        return -1;
    }

    if ((fd = socket(AF_UNIX, SOCK_STREAM, 0)) < 0){
        perror("socket");
        return -1;
    }

    memset(&sun, 0, sizeof(sun));
    sun.sun_family = AF_UNIX;
    strcpy(sun.sun_path, name);
    len = offsetof(struct sockaddr_un, sun_path) + strlen(name);

    if (connect(fd, (struct sockaddr *)&sun, len) < 0) {
        err = errno;
        close(fd);
        errno = err;
        perror("connect");
        return -1;
    }
    return fd;
}