#include <arpa/inet.h>
#include <errno.h>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <net/if.h>
#include <net/if_arp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define MAC_LEN 6
#define IP_LEN 4
#define REPLY_TIMEOUT_SEC 3

// RAW Socket 需要我们自己构造完整的“以太网头 + ARP 数据”。
// 标准以太网 IPv4 ARP 报文共 42 字节：以太网头 14 字节，ARP 部分 28 字节。
struct arp_packet {
    struct ethhdr eth;                 // 以太网头：源 MAC、目的 MAC、协议类型
    struct arphdr arp;                 // ARP 固定头：硬件类型、协议类型、操作码等
    uint8_t sender_mac[MAC_LEN];       // SHA：发送方 MAC 地址
    uint8_t sender_ip[IP_LEN];         // SPA：发送方 IP 地址
    uint8_t target_mac[MAC_LEN];       // THA：目标 MAC 地址
    uint8_t target_ip[IP_LEN];         // TPA：目标 IP 地址
} __attribute__((packed));
// packed 禁止编译器在字段间填充空字节，保证内存布局与网络报文完全一致。

// 构造 ARP 报文需要知道使用哪块网卡，以及该网卡的 MAC 和 IP。
struct local_info {
    int ifindex;                        // Linux 内核中的网卡编号
    uint8_t mac[MAC_LEN];              // 本机网卡 MAC 地址
    struct in_addr ip;                 // 本机网卡 IPv4 地址
};

static void error_exit(const char *message) {
    perror(message);
    exit(EXIT_FAILURE);
}

// ioctl 可以通过网卡名称（如 eth0）向内核查询网卡属性。类似终端命令 ip addr show eth0。
static void get_local_info(int fd, const char *ifname, struct local_info *info) {
    struct ifreq ifr;

    memset(&ifr, 0, sizeof(ifr));
    strncpy(ifr.ifr_name, ifname, IFNAMSIZ - 1);

    // SIOCGIFINDEX 获取网卡索引，SIOCGIFHWADDR 获取 MAC 地址，SIOCGIFADDR 获取 IP 地址。
    if (ioctl(fd, SIOCGIFINDEX, &ifr) < 0)
        error_exit("获取网卡索引失败");
    info->ifindex = ifr.ifr_ifindex;

    if (ioctl(fd, SIOCGIFHWADDR, &ifr) < 0)
        error_exit("获取 MAC 地址失败");
    memcpy(info->mac, ifr.ifr_hwaddr.sa_data, MAC_LEN);

    if (ioctl(fd, SIOCGIFADDR, &ifr) < 0)
        error_exit("获取 IP 地址失败");
    info->ip = ((struct sockaddr_in *)&ifr.ifr_addr)->sin_addr;
}

static int open_raw_socket(const char *ifname, struct local_info *info) {
    struct sockaddr_ll addr;

    // AF_PACKET 工作在数据链路层；SOCK_RAW 表示程序直接收发完整以太网帧。
    // ETH_P_ARP 让这个 socket 只接收 ARP 报文。
    int fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ARP));

    if (fd < 0)
        error_exit("创建 socket 失败");

    get_local_info(fd, ifname, info);
    memset(&addr, 0, sizeof(addr));
    addr.sll_family = AF_PACKET;
    addr.sll_protocol = htons(ETH_P_ARP);
    addr.sll_ifindex = info->ifindex;

    // 绑定网卡后，报文只通过指定网卡（如 eth0）收发。
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0)
        error_exit("bind 失败");
    return fd;
}

// 构造 ARP 报文的以太网头和 ARP 固定头，并填写发送方和目标方的 MAC/IP 地址。
static void build_packet(struct arp_packet *packet, uint16_t opcode,
                         const struct local_info *local,
                         const uint8_t dest_mac[MAC_LEN],
                         const struct in_addr *dest_ip) {
    memset(packet, 0, sizeof(*packet));

    // 填写以太网头。h_proto=0x0806 表示其载荷是 ARP 报文。
    memcpy(packet->eth.h_dest, dest_mac, MAC_LEN);
    memcpy(packet->eth.h_source, local->mac, MAC_LEN);
    packet->eth.h_proto = htons(ETH_P_ARP);

    // ARP 固定头：在 Ethernet 网络中查询 IPv4 地址对应的 MAC 地址。
    // htons 将主机字节序转换成网络字节序（网络统一使用大端序）。
    packet->arp.ar_hrd = htons(ARPHRD_ETHER);
    packet->arp.ar_pro = htons(ETH_P_IP);
    packet->arp.ar_hln = MAC_LEN;
    packet->arp.ar_pln = IP_LEN;
    // opcode=1 是 ARP 请求，opcode=2 是 ARP 响应。
    packet->arp.ar_op = htons(opcode);

    // 填写 ARP 头之后的四个地址字段。
    memcpy(packet->sender_mac, local->mac, MAC_LEN);
    memcpy(packet->sender_ip, &local->ip, IP_LEN);
    memcpy(packet->target_mac, dest_mac, MAC_LEN);
    memcpy(packet->target_ip, dest_ip, IP_LEN);
}

static void send_packet(int fd, int ifindex, const struct arp_packet *packet) {
    struct sockaddr_ll addr;

    // ARP 有效内容为 42 字节，这里补零到以太网最小帧长 60 字节。
    char frame[ETH_ZLEN] = {0};
    memcpy(frame, packet, sizeof(*packet));

    // sockaddr_ll 告诉内核从哪块网卡发出，以及以太网目的 MAC 是什么。
    memset(&addr, 0, sizeof(addr));
    addr.sll_family = AF_PACKET;
    addr.sll_protocol = htons(ETH_P_ARP);
    addr.sll_ifindex = ifindex;
    addr.sll_halen = MAC_LEN;
    memcpy(addr.sll_addr, packet->eth.h_dest, MAC_LEN);

    if (sendto(fd, frame, sizeof(frame), 0,
               (struct sockaddr *)&addr, sizeof(addr)) < 0)
        error_exit("sendto 失败");
}

// 按题目要求打印IP和MAC的映射关系
static void print_mapping(const char *name, const uint8_t ip[IP_LEN],
                          const uint8_t mac[MAC_LEN]) {
    char ip_text[INET_ADDRSTRLEN];

    // inet_ntop 把 4 字节二进制 IP 转成易于阅读的点分十进制字符串，并存入 ip_text。
    inet_ntop(AF_INET, ip, ip_text, sizeof(ip_text));
    printf("%s: %s -> %02x:%02x:%02x:%02x:%02x:%02x\n", name, ip_text,
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

static void print_packet(const char *action, const struct arp_packet *packet) {
    // ar_op 来自网络报文，使用 ntohs 转回本机字节序后再判断。
    printf("\n%s ARP %s\n", action,
           ntohs(packet->arp.ar_op) == ARPOP_REQUEST ? "请求" : "响应");
    print_mapping("发送方", packet->sender_ip, packet->sender_mac);
    print_mapping("目标方", packet->target_ip, packet->target_mac);
}

static int is_valid_arp_packet(const struct arp_packet *packet) {
    return ntohs(packet->eth.h_proto) == ETH_P_ARP &&
           ntohs(packet->arp.ar_hrd) == ARPHRD_ETHER &&
           ntohs(packet->arp.ar_pro) == ETH_P_IP &&
           packet->arp.ar_hln == MAC_LEN &&
           packet->arp.ar_pln == IP_LEN;
}

static void arp_request(const char *ifname, const char *target_ip_text) {
    // ARP 请求不知道目标 MAC，因此以太网目的地址使用广播地址。
    const uint8_t broadcast[MAC_LEN] = {
        0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    };
    struct local_info local;
    struct in_addr target_ip;
    struct arp_packet packet;
    struct timeval timeout;
    int fd;

    // inet_pton 把命令行中的点分十进制 IP 转为 4 字节二进制地址。
    if (inet_pton(AF_INET, target_ip_text, &target_ip) != 1) {
        fprintf(stderr, "IP 地址无效：%s\n", target_ip_text);
        exit(EXIT_FAILURE);
    }

    fd = open_raw_socket(ifname, &local);

    // 目标主机不存在时，recvfrom 会永久阻塞，因此给接收加上超时。
    timeout.tv_sec = REPLY_TIMEOUT_SEC;
    timeout.tv_usec = 0;
    if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) < 0)
        error_exit("设置接收超时失败");

    build_packet(&packet, ARPOP_REQUEST, &local, broadcast, &target_ip);
    // 以太网目的 MAC 是广播地址，但 ARP 的目标 MAC 因未知而填 0。
    memset(packet.target_mac, 0, MAC_LEN);
    send_packet(fd, local.ifindex, &packet);
    print_packet("发送", &packet);

    // recvfrom 会阻塞等待交付报文，直到收到 ARP 响应、超时或出错。
    while (1) {
        struct sockaddr_ll from;
        socklen_t from_len = sizeof(from);
        struct arp_packet reply;

        ssize_t n = recvfrom(fd, &reply, sizeof(reply), 0,
                            (struct sockaddr *)&from, &from_len);

        if (n < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK)
                fprintf(stderr, "\n等待 ARP 响应超时（%d 秒）\n", REPLY_TIMEOUT_SEC);
            else
                perror("recvfrom");
            break;
        }

        // 丢弃长度不足的报文 
        if ((size_t)n < sizeof(reply)) continue;
        
        // AF_PACKET 可能把本机刚发送的报文也交给程序。
        // PACKET_OUTGOING 表示该报文是本机发出的，不是从对端收到的。
        if (from.sll_pkttype == PACKET_OUTGOING) continue;

        // 部分设备回包的 THA 不一定填写正确，故只校验 IP 地址。
        if (is_valid_arp_packet(&reply) && 
            ntohs(reply.arp.ar_op) == ARPOP_REPLY &&
            memcmp(reply.sender_ip, &target_ip, IP_LEN) == 0 &&
            memcmp(reply.target_ip, &local.ip, IP_LEN) == 0) {
                print_packet("接收", &reply);
                break;
            }
    }
    close(fd);
}

static void arp_reply(const char *ifname) {
    struct local_info local;
    struct arp_packet request;
    int fd = open_raw_socket(ifname, &local);

    printf("正在网卡 %s 上等待 ARP 请求...\n", ifname);

    // 持续接收 ARP 报文，直到收到“目标 IP 等于本机 IP”的 ARP 请求。
    while (1) {
        struct sockaddr_ll from;
        socklen_t from_len = sizeof(from);

        ssize_t n = recvfrom(fd, &request, sizeof(request), 0,
                            (struct sockaddr *)&from, &from_len);

        if (n < 0) {
            perror("recvfrom");
            break;
        }

        if ((size_t)n < sizeof(request)) continue;

        if (from.sll_pkttype == PACKET_OUTGOING) continue;

        if (is_valid_arp_packet(&request) && ntohs(request.arp.ar_op) == ARPOP_REQUEST &&
            memcmp(request.target_ip, &local.ip, IP_LEN) == 0) {
            struct arp_packet reply;
            struct in_addr requester_ip;

            print_packet("接收", &request);

            memcpy(&requester_ip, request.sender_ip, IP_LEN);

            build_packet(&reply, ARPOP_REPLY, &local,
                        request.sender_mac, &requester_ip);

            send_packet(fd, local.ifindex, &reply);
            print_packet("发送", &reply);
        }
    }
    close(fd);
}

int main(int argc, char *argv[]) {
    if (argc == 4 && strcmp(argv[1], "request") == 0)
        arp_request(argv[2], argv[3]);
    else if (argc == 3 && strcmp(argv[1], "reply") == 0)
        arp_reply(argv[2]);
    else {
        printf("用法：\n");
        printf("  sudo %s request <网卡> <目标 IP>\n", argv[0]);
        printf("  sudo %s reply   <网卡>\n", argv[0]);
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}