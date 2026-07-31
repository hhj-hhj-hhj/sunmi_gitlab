#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <errno.h>
#include <stddef.h>
#include <unistd.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>

#define QLEN	10
#define	STALE	30	/* client's name can't be older than this (sec) */
#define SOCKET_PATH "./tmp/unix_socket.sock"
#define BUF_SIZE 256
#define MAX_MESSAGES 100

char message_list[MAX_MESSAGES][BUF_SIZE];
int message_count = 0;

/*
 * 保护 message_list 和 message_count。
 */
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;

static int serv_listen(const char *name);
static void *recv_thread(void *arg);
static void print_list(void);

int main() {
    int listen_fd = serv_listen(SOCKET_PATH);
    if(listen_fd < 0) {
        return EXIT_FAILURE;
    }

    pthread_t tid;
    int err = pthread_create(&tid, NULL, recv_thread, &listen_fd);

    if (err != 0) {
        fprintf(stderr, "pthread_create: %s\n", strerror(err));
        close(listen_fd);
        unlink(SOCKET_PATH);
        return EXIT_FAILURE;
    }

    printf("server 已启动，等待客户端连接...\n");
    printf("输入 'list' 查看已接收的字符串；输入 'quit' 退出 server。\n");

    char command[BUF_SIZE];

    while(1) {
        fflush(stdout);
        if(fgets(command, sizeof(command), stdin) == NULL) {
            break;
        }
        if(strcmp(command, "\n") == 0) continue;
        if(strcmp(command, "quit\n") == 0 || strcmp(command, "quit") == 0) {
            break;
        } else if(strcmp(command, "list\n") == 0 || strcmp(command, "list") == 0) {
            print_list();
        } else {
            printf("未知命令: %s", command);
        }
    }
    
    err = pthread_cancel(tid);
    if (err != 0) {
        fprintf(stderr, "pthread_cancel: %s\n", strerror(err));
    }

    err = pthread_join(tid, NULL);
    if (err != 0) {
        fprintf(stderr, "pthread_join: %s\n", strerror(err));
    }

    close(listen_fd);
    unlink(SOCKET_PATH);
    pthread_mutex_destroy(&mutex);

    printf("关闭服务器\n");

    return EXIT_SUCCESS;
}

/*
 * Create a server endpoint of a connection.
 * Returns fd if all OK, <0 on error.
 */
static int serv_listen(const char *name)
{
	int					fd, len, err;
	struct sockaddr_un	un;

	if (strlen(name) >= sizeof(un.sun_path)) {
		errno = ENAMETOOLONG;
        perror("lenth of name");
		return -1;
	}

	/* create a UNIX domain stream socket */
	if ((fd = socket(AF_UNIX, SOCK_STREAM, 0)) < 0) {
        perror("socket");
        return -1;
    }

	unlink(name);	/* in case it already exists */

	/* fill in socket address structure */
	memset(&un, 0, sizeof(un));
	un.sun_family = AF_UNIX;
	strcpy(un.sun_path, name);
	len = offsetof(struct sockaddr_un, sun_path) + strlen(name) + 1;

	/* bind the name to the descriptor */
	if (bind(fd, (struct sockaddr *)&un, len) < 0) {
        err = errno;
        close(fd);
        errno = err;
        perror("bind");
        return -1;
	}

	if (listen(fd, QLEN) < 0) {	/* tell kernel we're a server */
		err = errno;
        close(fd);
        errno = err;
        perror("listen");
        return -1;
	}
	return fd;
}

static void print_list(void)
{
    int i;

    pthread_mutex_lock(&mutex);

    if (message_count == 0) {
        printf("字符串列表为空\n");
    } else {
        printf("字符串列表长度为: %d\n", message_count);

        for (i = 0; i < message_count; i++) {
            printf("%d. %s", i + 1, message_list[i]);
        }
    }

    pthread_mutex_unlock(&mutex);
}

static void *recv_thread(void *arg)
{
    int listen_fd;
    int client_fd;
    int read_n;
    char buffer[BUF_SIZE];

    listen_fd = *(int *)arg;

    while (1) {
        client_fd = accept(listen_fd, NULL, NULL);
        if (client_fd < 0) {
            if (errno == EINTR) {
                continue;
            }

            perror("accept");
            break;
        }

        printf("\nclient connected\n");

        while (1) {
            /*
             * 一次 read 读取 client 发送的一整行。
             */
            read_n = read(client_fd, buffer, sizeof(buffer) - 1);

            if (read_n < 0) {
                if (errno == EINTR) {
                    continue;
                }

                perror("read");
                break;
            }

            if (read_n == 0) {
                printf("\nclient disconnected\n");
                break;
            }

            buffer[read_n] = '\0';

            if (buffer[0] == '\0') {
                continue;
            }

            /*
             * 修改共享数组前加锁。
             */
            pthread_mutex_lock(&mutex);

            if (message_count < MAX_MESSAGES) {
                strncpy(message_list[message_count],
                        buffer,
                        BUF_SIZE - 1);

                message_list[message_count][BUF_SIZE - 1] = '\0';
                message_count++;
            } else {
                printf("字符串列表已满\n");
            }

            pthread_mutex_unlock(&mutex);

            printf("\n收到客户端消息: %s", buffer);
        }

        close(client_fd);
    }

    return NULL;
}