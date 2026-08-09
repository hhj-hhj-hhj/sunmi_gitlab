// TCP/UDP 客户端与服务器的公共定义
#ifndef COMMON_H
#define COMMON_H

#include <netinet/in.h>
#include <stddef.h>
#include <stdint.h>

#define DEFAULT_PORT 8888
#define MAX_MESSAGE (1024 * 1024) // 单条消息上限 1 MB
#define UDP_HEAD 16               // 自定义 UDP 头部长度
#define UDP_DATAGRAM 1400         // 单个数据报不超过常见 MTU
#define UDP_PAYLOAD (UDP_DATAGRAM - UDP_HEAD) // UDP 数据报中可用的负载长度
#define UDP_TIMEOUT 10 // 服务器回收空闲会话的秒数

enum { UDP_HELLO = 1, UDP_READY, UDP_DATA, UDP_CLOSE };

void die(const char *reason);
uint16_t arg_port(int argc, char **argv, int index);
int server_socket(int type, uint16_t port);
int server_address(const char *ip, uint16_t port, struct sockaddr_in *addr);
void peer_name(const struct sockaddr_in *addr, char *buf, size_t size);
void show_message(const char *tag, const char *msg, size_t len);

// TCP：4 字节长度前缀保证消息边界
int tcp_send(int fd, const char *msg, size_t len);      // 0 成功，-1 出错
int tcp_recv(int fd, char **msg, size_t *len);          // 1 成功，0 对端关闭，-1 出错
void tcp_echo(int fd, const struct sockaddr_in *peer);

// UDP：先握手得到会话端口，数据按应用层分片收发
int udp_wait_hello(int fd, struct sockaddr_in *peer);
int udp_open_session(const struct sockaddr_in *peer, uint16_t *port);
int udp_send_ready(int fd, const struct sockaddr_in *peer, uint16_t port);
int udp_connect(int fd, const struct sockaddr_in *server);
int udp_send(int fd, const char *msg, size_t len, uint32_t id); // 0 成功，-1 出错
int udp_recv(int fd, char **msg, size_t *len);                  // 1 成功，0 收到关闭包，-1 出错
int udp_close(int fd);
void udp_echo(int fd, const struct sockaddr_in *peer);

#endif
