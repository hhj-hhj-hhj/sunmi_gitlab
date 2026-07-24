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

#define QLEN	10
#define	STALE	30	/* client's name can't be older than this (sec) */
#define SOCKET_PATH "./tmp/unix_socket.sock"
#define BUF_SIZE 256

static int serv_listen(const char *name);

int main() {
    int listen_fd = serv_listen(SOCKET_PATH);
    if(listen_fd < 0) {
        return EXIT_FAILURE;
    }

    int client_fd = accept(listen_fd, NULL, NULL);
    if (client_fd < 0) {
        perror("accept error");
        close(listen_fd);
        unlink(SOCKET_PATH);
        return EXIT_FAILURE;
    }

    char buffer[BUF_SIZE];
    while(1) {
        int n = read(client_fd, buffer, sizeof(buffer) - 1);
        if(n < 0) {
            perror("read");
            break;
        }
        if(n == 0) {
            printf("client disconnected\n");
            break;
        }
        buffer[n] = '\0';
        printf("receive %d bytes from client: %s", n, buffer);
    }

    close(client_fd);
    close(listen_fd);
    unlink(SOCKET_PATH);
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
	len = offsetof(struct sockaddr_un, sun_path) + strlen(name);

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