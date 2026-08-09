#include <arpa/inet.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define DOMAIN "sunmi.com"
#define DNS_PORT 53
#define TIMEOUT_SECONDS 3
#define BUFFER_SIZE 512

static uint16_t read_u16(const uint8_t *data) {
    return (uint16_t)(data[0] << 8 | data[1]);
}

static uint32_t read_u32(const uint8_t *data) {
    return (uint32_t)data[0] << 24 | (uint32_t)data[1] << 16 |
           (uint32_t)data[2] << 8 | data[3];
}

static const char *rcode_text(uint16_t rcode) {
    static const char *names[] = {
        "NOERROR", "FORMERR", "SERVFAIL", "NXDOMAIN", "NOTIMP", "REFUSED"
    };

    return rcode < 6 ? names[rcode] : "OTHER";
}

// 构造 DNS 查询：12 字节 Header + QNAME + QTYPE + QCLASS。
static size_t build_query(uint8_t *packet, uint16_t id) {
    const char *label = DOMAIN;
    size_t offset = 12;

    memset(packet, 0, 12);
    packet[0] = (uint8_t)(id >> 8);
    packet[1] = (uint8_t)id;
    packet[2] = 0x01; // RD=1，请求递归查询。
    packet[5] = 1;    // QDCOUNT=1。

    // 域名按“长度 + 标签”编码，例如 sunmi.com 编码为 5sunmi3com0。
    while (*label != '\0') {
        const char *dot = strchr(label, '.');
        size_t length = dot == NULL ? strlen(label) : (size_t)(dot - label);

        packet[offset++] = (uint8_t)length;
        memcpy(packet + offset, label, length);
        offset += length;
        if (dot == NULL) {
            break;
        }
        label = dot + 1;
    }
    packet[offset++] = 0;
    packet[offset++] = 0;
    packet[offset++] = 1; // QTYPE=A。
    packet[offset++] = 0;
    packet[offset++] = 1; // QCLASS=IN。
    return offset;
}

// 跳过域名字段，响应中的域名常用 0xc0 开头的压缩指针表示。
static int skip_name(const uint8_t *packet, size_t length, size_t *offset) {
    while (*offset < length) {
        uint8_t label_length = packet[*offset];

        if ((label_length & 0xc0) == 0xc0) {
            *offset += 2;
            return 0;
        }
        *offset += 1;
        if (label_length == 0) {
            return 0;
        }
        *offset += label_length;
    }
    return -1;
}

static int print_response(const uint8_t *packet, size_t length, uint16_t id) {
    uint16_t flags;
    uint16_t question_count;
    uint16_t answer_count;
    uint16_t index;
    size_t offset = 12;

    if (length < 12 || read_u16(packet) != id ||
        (read_u16(packet + 2) & 0x8000) == 0) {
        printf("  收到的报文不是本次查询的 DNS 响应\n");
        return 0;
    }

    flags = read_u16(packet + 2);
    question_count = read_u16(packet + 4);
    answer_count = read_u16(packet + 6);
    printf("  ID=0x%04x, RCODE=%s, RD=%u, RA=%u, TC=%u, QDCOUNT=%u, ANCOUNT=%u\n",
           id, rcode_text(flags & 0x0f), (flags >> 8) & 1, (flags >> 7) & 1,
           (flags >> 9) & 1, question_count, answer_count);

    for (index = 0; index < question_count; ++index) {
        if (skip_name(packet, length, &offset) < 0) {
            return 0;
        }
        offset += 4;
    }

    for (index = 0; index < answer_count; ++index) {
        uint16_t type;
        uint32_t ttl;
        uint16_t data_length;

        if (skip_name(packet, length, &offset) < 0 || offset + 10 > length) {
            printf("  响应格式错误\n");
            return 0;
        }
        type = read_u16(packet + offset);
        ttl = read_u32(packet + offset + 4);
        data_length = read_u16(packet + offset + 8);
        offset += 10;
        if (offset + data_length > length) {
            printf("  响应格式错误\n");
            return 0;
        }

        if (type == 1 && data_length == 4) {
            char address_text[INET_ADDRSTRLEN];

            inet_ntop(AF_INET, packet + offset, address_text,
                      sizeof(address_text));
            printf("  Answer #%u: TYPE=A, TTL=%u, 地址=%s\n", index + 1, ttl,
                   address_text);
        } else {
            printf("  Answer #%u: TYPE=%u, TTL=%u, RDLENGTH=%u（只解析 A 记录）\n",
                   index + 1, type, ttl, data_length);
        }
        offset += data_length;
    }
    return 1;
}

static int query_server(const struct in_addr *server, uint16_t id) {
    struct sockaddr_in address;
    struct timeval timeout;
    uint8_t query[BUFFER_SIZE];
    uint8_t response[BUFFER_SIZE];
    size_t query_length = build_query(query, id);
    ssize_t received;
    int result = 0;
    int fd = socket(AF_INET, SOCK_DGRAM, 0);

    if (fd < 0) {
        perror("  创建 UDP socket 失败");
        return 0;
    }
    timeout.tv_sec = TIMEOUT_SECONDS;
    timeout.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));

    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(DNS_PORT);
    address.sin_addr = *server;

    // WAN 断开且本机没有可用路由时，sendto 会直接失败。
    if (sendto(fd, query, query_length, 0, (struct sockaddr *)&address,
               sizeof(address)) < 0) {
        perror("  发送 DNS 查询失败");
    } else {
        received = recvfrom(fd, response, sizeof(response), 0, NULL, NULL);
        if (received < 0) {
            printf("  %d 秒内无响应（DNS Server 不可达或 WAN 无网络）\n",
                   TIMEOUT_SECONDS);
        } else {
            printf("  收到 %zd 字节响应\n", received);
            result = print_response(response, (size_t)received, id);
        }
    }
    close(fd);
    return result;
}

int main(void) {
    FILE *file = fopen("/etc/resolv.conf", "r");
    char line[256];
    uint16_t id = (uint16_t)getpid();
    int total = 0;
    int success = 0;

    if (file == NULL) {
        perror("打开 /etc/resolv.conf 失败");
        return EXIT_FAILURE;
    }

    // 逐行取出系统配置的 IPv4 DNS Server，并依次查询。
    while (fgets(line, sizeof(line), file) != NULL) {
        char keyword[32];
        char address_text[64];
        struct in_addr server;

        if (sscanf(line, " %31s %63s", keyword, address_text) != 2 ||
            strcmp(keyword, "nameserver") != 0 ||
            inet_pton(AF_INET, address_text, &server) != 1) {
            continue;
        }
        printf("\n[%d] 向 %s:%d 查询 %s 的 A 记录\n", ++total, address_text,
               DNS_PORT, DOMAIN);
        success += query_server(&server, id++);
    }
    fclose(file);

    if (total == 0) {
        fprintf(stderr, "/etc/resolv.conf 中没有 IPv4 DNS Server\n");
        return EXIT_FAILURE;
    }
    printf("\n查询完成：%d/%d 个 DNS Server 返回有效响应\n", success, total);
    return success > 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
