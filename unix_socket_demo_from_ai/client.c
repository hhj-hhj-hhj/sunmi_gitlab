#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "./tmp/unix_socket.sock"
#define MAX_MESSAGE_LENGTH 255

static int connect_to_server(void);
static int write_all(int fd, const char *buffer, size_t length);

int main(void)
{
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return EXIT_FAILURE;
    }

    int fd = connect_to_server();
    if (fd < 0) {
        return EXIT_FAILURE;
    }

    printf("已连接到 server。\n");
    printf("输入字符串，每行发送一次；输入 quit 退出 client。\n");

    char *line = NULL;
    size_t capacity = 0;
    int exit_status = EXIT_SUCCESS;

    while (getline(&line, &capacity, stdin) >= 0) {
        size_t length = strlen(line);
        while (length > 0 && (line[length - 1] == '\n' || line[length - 1] == '\r')) {
            --length;
        }

        if (length == 0) {
            continue;
        }
        if (length == 4 && memcmp(line, "quit", 4) == 0) {
            break;
        }
        if (length > MAX_MESSAGE_LENGTH) {
            fprintf(stderr, "消息不能超过 %d 个字节，未发送\n", MAX_MESSAGE_LENGTH);
            continue;
        }

        if (write_all(fd, line, length) < 0 || write_all(fd, "\n", 1) < 0) {
            perror("write");
            exit_status = EXIT_FAILURE;
            break;
        }
    }

    if (ferror(stdin)) {
        perror("getline");
        exit_status = EXIT_FAILURE;
    }

    free(line);
    close(fd);
    printf("client 已退出\n");
    return exit_status;
}

static int connect_to_server(void)
{
    struct sockaddr_un address;

    if (strlen(SOCKET_PATH) >= sizeof(address.sun_path)) {
        errno = ENAMETOOLONG;
        perror("socket path");
        return -1;
    }

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        return -1;
    }

    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    memcpy(address.sun_path, SOCKET_PATH, sizeof(SOCKET_PATH));
    socklen_t address_length = (socklen_t)(offsetof(struct sockaddr_un, sun_path)
                                           + sizeof(SOCKET_PATH));

    if (connect(fd, (struct sockaddr *)&address, address_length) < 0) {
        int saved_errno = errno;
        close(fd);
        errno = saved_errno;
        perror("connect");
        return -1;
    }

    return fd;
}

static int write_all(int fd, const char *buffer, size_t length)
{
    size_t sent = 0;

    while (sent < length) {
        ssize_t result = write(fd, buffer + sent, length - sent);
        if (result < 0) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        if (result == 0) {
            errno = EPIPE;
            return -1;
        }
        sent += (size_t)result;
    }

    return 0;
}