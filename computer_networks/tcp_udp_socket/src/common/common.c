// 公共实现：地址处理、TCP 长度前缀收发、UDP 应用层分片收发
#include "common.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

// UDP 自定义头部，各字段按网络字节序传输
struct udp_head {
    uint16_t type;
    uint16_t index; // 分片序号
    uint16_t count; // 分片总数
    uint16_t port;  // READY 包携带的会话端口
    uint32_t id;    // 消息编号
    uint32_t total; // 消息总长度
};

void die(const char *reason)
{
    perror(reason);
    exit(EXIT_FAILURE);
}

uint16_t arg_port(int argc, char **argv, int index)
{
    unsigned long port = argc > index ? strtoul(argv[index], NULL, 10) : 0;

    return port > 0 && port < 65536 ? (uint16_t)port : DEFAULT_PORT;
}

int server_socket(int type, uint16_t port)
{
    struct sockaddr_in addr;
    int on = 1;
    int fd = socket(AF_INET, type, 0);

    if (fd == -1) {
        die("socket");
    }
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        die("bind");
    }
    if (type == SOCK_STREAM && listen(fd, 128) == -1) {
        die("listen");
    }
    return fd;
}

int server_address(const char *ip, uint16_t port, struct sockaddr_in *addr)
{
    memset(addr, 0, sizeof(*addr));
    addr->sin_family = AF_INET;
    addr->sin_port = htons(port);
    return inet_pton(AF_INET, ip, &addr->sin_addr) == 1 ? 0 : -1;
}

void peer_name(const struct sockaddr_in *addr, char *buf, size_t size)
{
    char ip[INET_ADDRSTRLEN];

    inet_ntop(AF_INET, &addr->sin_addr, ip, sizeof(ip));
    snprintf(buf, size, "%s:%u", ip, ntohs(addr->sin_port));
}


void show_message(const char *tag, const char *msg, size_t len)
{
    printf("%s %zu 字节：%.*s\n", tag, len, (int)len, msg);
    fflush(stdout);
}

static int write_all(int fd, const char *buf, size_t len)
{
    size_t sent = 0;

    while (sent < len) {
        ssize_t n = send(fd, buf + sent, len - sent, MSG_NOSIGNAL);
        if (n <= 0) {
            return -1;
        }
        sent += (size_t)n;
    }
    return 0;
}

static int read_all(int fd, char *buf, size_t len)
{
    size_t got = 0;

    while (got < len) {
        ssize_t n = recv(fd, buf + got, len - got, 0);
        if (n == 0) {
            return 0;
        }
        if (n < 0) {
            return -1;
        }
        got += (size_t)n;
    }
    return 1;
}

int tcp_send(int fd, const char *msg, size_t len)
{
    uint32_t prefix = htonl((uint32_t)len);

    if (len > MAX_MESSAGE) {
        errno = EMSGSIZE;
        return -1;
    }
    if (write_all(fd, (char *)&prefix, sizeof(prefix)) == -1) {
        return -1;
    }
    return write_all(fd, msg, len);
}

int tcp_recv(int fd, char **msg, size_t *len)
{
    uint32_t prefix;
    int r = read_all(fd, (char *)&prefix, sizeof(prefix));

    if (r <= 0) {
        return r;
    }
    *len = ntohl(prefix);
    if (*len > MAX_MESSAGE) {
        errno = EMSGSIZE;
        return -1;
    }
    *msg = malloc(*len + 1);
    if (*msg == NULL) {
        return -1;
    }
    // 长度前缀之后必须收满，收到半条消息按出错处理
    r = read_all(fd, *msg, *len);
    if (r != 1) {
        free(*msg);
        *msg = NULL;
        if (r == 0) {
            errno = EPIPE;
        }
        return -1;
    }
    (*msg)[*len] = '\0';
    return 1;
}

void tcp_echo(int fd, const struct sockaddr_in *peer)
{
    char name[32];

    peer_name(peer, name, sizeof(name));
    printf("客户端接入：%s\n", name);
    while (1) {
        char *msg;
        size_t len;
        int r = tcp_recv(fd, &msg, &len);

        // r ≤ 0 时， msg在 tcp_recv 内部已经释放，无需再 free
        if (r == 0) {
            printf("客户端断开：%s\n", name);
            break;
        }
        if (r < 0) {
            perror("接收失败");
            break;
        }
        show_message(name, msg, len);
        if (tcp_send(fd, msg, len) == -1) {
            perror("回显失败");
            free(msg);
            break;
        }
        free(msg);
    }
}

static int send_control(int fd, int type, uint16_t port,
                        const struct sockaddr_in *peer)
{
    struct udp_head head;
    ssize_t n;

    memset(&head, 0, sizeof(head));
    head.type = htons((uint16_t)type);
    head.port = htons(port);
    if (peer == NULL) {
        n = send(fd, &head, sizeof(head), 0);
    } else {
        n = sendto(fd, &head, sizeof(head), 0,
                   (const struct sockaddr *)peer, sizeof(*peer));
    }
    return n == (ssize_t)sizeof(head) ? 0 : -1;
}

int udp_wait_hello(int fd, struct sockaddr_in *peer)
{
    struct udp_head head;
    socklen_t len = sizeof(*peer);

    while (1) {
        ssize_t n = recvfrom(fd, &head, sizeof(head), 0,
                             (struct sockaddr *)peer, &len);
        if (n == -1) {
            return -1;
        }
        if (n == (ssize_t)sizeof(head) && ntohs(head.type) == UDP_HELLO) {
            return 0;
        }
    }
}

// 为每个客户端另开一个 socket，使各会话互不干扰
int udp_open_session(const struct sockaddr_in *peer, uint16_t *port)
{
    struct sockaddr_in local;
    struct timeval timeout = {UDP_TIMEOUT, 0};
    socklen_t len = sizeof(local);
    int fd = socket(AF_INET, SOCK_DGRAM, 0);

    if (fd == -1) {
        return -1;
    }
    memset(&local, 0, sizeof(local));
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *)&local, sizeof(local)) == -1 ||
        connect(fd, (const struct sockaddr *)peer, sizeof(*peer)) == -1 ||
        getsockname(fd, (struct sockaddr *)&local, &len) == -1) {
        close(fd);
        return -1;
    }
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    *port = ntohs(local.sin_port);
    return fd;
}

int udp_send_ready(int fd, const struct sockaddr_in *peer, uint16_t port)
{
    return send_control(fd, UDP_READY, port, peer);
}

int udp_connect(int fd, const struct sockaddr_in *server)
{
    struct udp_head head;
    struct sockaddr_in session = *server;
    struct timeval timeout = {5, 0};
    ssize_t n;

    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    if (send_control(fd, UDP_HELLO, 0, server) == -1) {
        return -1;
    }
    n = recv(fd, &head, sizeof(head), 0);
    if (n != (ssize_t)sizeof(head) || ntohs(head.type) != UDP_READY) {
        errno = ETIMEDOUT;
        return -1;
    }
    session.sin_port = head.port;
    return connect(fd, (struct sockaddr *)&session, sizeof(session));
}

int udp_send(int fd, const char *msg, size_t len, uint32_t id)
{
    char packet[UDP_DATAGRAM];
    struct udp_head head;
    uint16_t count = len ? (uint16_t)((len + UDP_PAYLOAD - 1) / UDP_PAYLOAD) : 1;
    uint16_t i;

    if (len > MAX_MESSAGE) {
        errno = EMSGSIZE;
        return -1;
    }
    memset(&head, 0, sizeof(head));
    head.type = htons(UDP_DATA);
    head.count = htons(count);
    head.id = htonl(id);
    head.total = htonl((uint32_t)len);
    for (i = 0; i < count; i++) {
        size_t off = (size_t)i * UDP_PAYLOAD;
        size_t part = len - off > UDP_PAYLOAD ? UDP_PAYLOAD : len - off;

        head.index = htons(i);
        memcpy(packet, &head, sizeof(head));
        memcpy(packet + sizeof(head), msg + off, part);
        if (send(fd, packet, sizeof(head) + part, 0) == -1) {
            return -1;
        }
    }
    return 0;
}

int udp_recv(int fd, char **msg, size_t *len)
{
    char packet[UDP_DATAGRAM];
    char *data = NULL;
    char *got = NULL;
    uint32_t id = 0, total = 0;
    uint16_t count = 0, done = 0;

    while (1) {
        struct udp_head head;
        ssize_t n = recv(fd, packet, sizeof(packet), 0);
        size_t part, off;

        if (n < 0) {
            free(data);
            free(got);
            return -1;
        }
        if (n < (ssize_t)sizeof(head)) {
            continue;
        }
        memcpy(&head, packet, sizeof(head));
        if (ntohs(head.type) == UDP_CLOSE) {
            free(data);
            free(got);
            return 0;
        }
        if (ntohs(head.type) != UDP_DATA || ntohs(head.count) == 0 ||
            ntohl(head.total) > MAX_MESSAGE ||
            ntohs(head.index) >= ntohs(head.count)) {
            continue;
        }
        if (data == NULL) { // 以第一个分片确定这条消息的大小
            total = ntohl(head.total);
            count = ntohs(head.count);
            id = ntohl(head.id);
            data = malloc(total + 1);
            got = calloc(count, 1);
            if (data == NULL || got == NULL) {
                free(data);
                free(got);
                return -1;
            }
        }
        if (ntohl(head.id) != id || ntohl(head.total) != total ||
            ntohs(head.count) != count) {
            continue;
        }
        off = (size_t)ntohs(head.index) * UDP_PAYLOAD;
        part = (size_t)n - sizeof(head);
        if (off + part > total) {
            continue;
        }
        if (!got[ntohs(head.index)]) {
            memcpy(data + off, packet + sizeof(head), part);
            got[ntohs(head.index)] = 1;
            done++;
        }
        if (done == count) {
            data[total] = '\0';
            free(got);
            *msg = data;
            *len = total;
            return 1;
        }
    }
}

int udp_close(int fd)
{
    return send_control(fd, UDP_CLOSE, 0, NULL);
}

void udp_echo(int fd, const struct sockaddr_in *peer)
{
    char name[32];
    uint32_t id = 1;

    peer_name(peer, name, sizeof(name));
    printf("客户端接入：%s\n", name);
    while (1) {
        char *msg;
        size_t len;
        int r = udp_recv(fd, &msg, &len);

        if (r == 0) {
            printf("客户端断开：%s\n", name);
            break;
        }
        if (r < 0) {
            // 客户端异常退出不会发关闭包，只能靠接收超时回收会话
            printf("客户端超时：%s\n", name);
            break;
        }
        show_message(name, msg, len);
        if (udp_send(fd, msg, len, id++) == -1) {
            perror("回显失败");
            free(msg);
            break;
        }
        free(msg);
    }
}
