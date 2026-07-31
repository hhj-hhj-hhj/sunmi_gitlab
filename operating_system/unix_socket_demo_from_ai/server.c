#include <errno.h>
#include <poll.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_DIR "./tmp"
#define SOCKET_PATH SOCKET_DIR "/unix_socket.sock"
#define LISTEN_BACKLOG 10
#define MAX_MESSAGES 100
#define MAX_MESSAGE_LENGTH 255
#define READ_BUFFER_SIZE 512
#define POLL_TIMEOUT_MS 200

static char message_list[MAX_MESSAGES][MAX_MESSAGE_LENGTH + 1];
static size_t message_count;
static pthread_mutex_t message_mutex = PTHREAD_MUTEX_INITIALIZER;
static atomic_bool stopping = ATOMIC_VAR_INIT(0);

static int create_server_socket(void);
static void *receive_thread(void *argument);
static void receive_client(int client_fd);
static void store_message(const char *message);
static void print_messages(void);

int main(void)
{
    int listen_fd = create_server_socket();
    if (listen_fd < 0) {
        return EXIT_FAILURE;
    }

    pthread_t thread;
    int error = pthread_create(&thread, NULL, receive_thread, &listen_fd);
    if (error != 0) {
        fprintf(stderr, "pthread_create: %s\n", strerror(error));
        close(listen_fd);
        unlink(SOCKET_PATH);
        return EXIT_FAILURE;
    }

    printf("server 已启动，等待客户端连接...\n");
    printf("输入 list 查看字符串列表，输入 quit 退出。\n");

    char command[256];
    while (fgets(command, sizeof(command), stdin) != NULL) {
        command[strcspn(command, "\r\n")] = '\0';

        if (command[0] == '\0') {
            continue;
        }
        if (strcmp(command, "list") == 0) {
            print_messages();
        } else if (strcmp(command, "quit") == 0) {
            break;
        } else {
            printf("未知命令: %s\n", command);
        }
    }

    atomic_store(&stopping, 1);
    error = pthread_join(thread, NULL);
    if (error != 0) {
        fprintf(stderr, "pthread_join: %s\n", strerror(error));
    }

    close(listen_fd);
    unlink(SOCKET_PATH);
    pthread_mutex_destroy(&message_mutex);
    printf("server 已退出\n");

    return error == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

static int create_server_socket(void)
{
    struct sockaddr_un address;

    if (mkdir(SOCKET_DIR, 0777) < 0 && errno != EEXIST) {
        perror("mkdir");
        return -1;
    }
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

    unlink(SOCKET_PATH);
    if (bind(fd, (struct sockaddr *)&address, address_length) < 0) {
        int saved_errno = errno;
        close(fd);
        errno = saved_errno;
        perror("bind");
        return -1;
    }
    if (listen(fd, LISTEN_BACKLOG) < 0) {
        int saved_errno = errno;
        close(fd);
        unlink(SOCKET_PATH);
        errno = saved_errno;
        perror("listen");
        return -1;
    }

    return fd;
}

static void *receive_thread(void *argument)
{
    int listen_fd = *(int *)argument;

    while (!atomic_load(&stopping)) {
        struct pollfd descriptor = {
            .fd = listen_fd,
            .events = POLLIN
        };
        int ready = poll(&descriptor, 1, POLL_TIMEOUT_MS);

        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            break;
        }
        if (ready == 0 || atomic_load(&stopping)) {
            continue;
        }
        if ((descriptor.revents & POLLIN) == 0) {
            continue;
        }

        int client_fd = accept(listen_fd, NULL, NULL);
        if (client_fd < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("accept");
            break;
        }

        printf("client 已连接\n");
        receive_client(client_fd);
        close(client_fd);
        printf("client 已断开\n");
    }

    return NULL;
}

static void receive_client(int client_fd)
{
    char read_buffer[READ_BUFFER_SIZE];
    char message[MAX_MESSAGE_LENGTH + 1];
    size_t message_length = 0;
    int discarding = 0;

    while (!atomic_load(&stopping)) {
        struct pollfd descriptor = {
            .fd = client_fd,
            .events = POLLIN
        };
        int ready = poll(&descriptor, 1, POLL_TIMEOUT_MS);

        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll client");
            return;
        }
        if (ready == 0) {
            continue;
        }
        if ((descriptor.revents & (POLLIN | POLLHUP)) == 0) {
            return;
        }

        ssize_t bytes_read = read(client_fd, read_buffer, sizeof(read_buffer));
        if (bytes_read < 0) {
            if (errno == EINTR) {
                continue;
            }
            perror("read");
            return;
        }
        if (bytes_read == 0) {
            if (!discarding && message_length > 0) {
                message[message_length] = '\0';
                store_message(message);
            }
            return;
        }

        for (ssize_t index = 0; index < bytes_read; ++index) {
            char character = read_buffer[index];

            if (character == '\n') {
                if (discarding) {
                    fprintf(stderr, "消息过长，已丢弃\n");
                } else {
                    if (message_length > 0 && message[message_length - 1] == '\r') {
                        --message_length;
                    }
                    if (message_length > 0) {
                        message[message_length] = '\0';
                        store_message(message);
                    }
                }
                message_length = 0;
                discarding = 0;
            } else if (!discarding) {
                if (message_length < MAX_MESSAGE_LENGTH) {
                    message[message_length++] = character;
                } else {
                    discarding = 1;
                }
            }
        }
    }
}

static void store_message(const char *message)
{
    pthread_mutex_lock(&message_mutex);

    if (message_count < MAX_MESSAGES) {
        memcpy(message_list[message_count], message, strlen(message) + 1);
        ++message_count;
        printf("收到客户端消息: %s\n", message);
    } else {
        fprintf(stderr, "字符串列表已满，消息未保存\n");
    }

    pthread_mutex_unlock(&message_mutex);
}

static void print_messages(void)
{
    pthread_mutex_lock(&message_mutex);

    if (message_count == 0) {
        printf("字符串列表为空\n");
    } else {
        printf("字符串列表长度: %zu\n", message_count);
        for (size_t index = 0; index < message_count; ++index) {
            printf("%zu. %s\n", index + 1, message_list[index]);
        }
    }

    pthread_mutex_unlock(&message_mutex);
}