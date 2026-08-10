# DNS（IPv4）简易客户端

从本机 `/etc/resolv.conf` 读取系统配置的 IPv4 DNS Server，依次向每台服务器发送
`sunmi.com` 的 A 记录查询，并把响应解析后打印到终端。DNS 报文全部手工构造与解析，
不使用 `getaddrinfo()`、`res_query()` 等系统解析接口。

运行结果与抓包的逐字段分析见 [输出与分析.md](输出与分析.md)。

## 目录

```
dns_client.c   代码
Makefile       编译脚本
tmp/           抓包文件存放目录
```

## 编译

```bash
make
make clean
```

## 运行

普通用户即可运行，无需 root。

```bash
./dns_client
```

输出形如：

```
[1] 向 192.168.1.1:53 查询 sunmi.com 的 A 记录
  收到 43 字节响应
  ID=0x42f1, RCODE=NOERROR, RD=1, RA=1, TC=0, QDCOUNT=1, ANCOUNT=1
  Answer #1: TYPE=A, TTL=60, 地址=47.96.23.195

查询完成：1/1 个 DNS Server 返回有效响应
```

退出码：至少一台服务器返回有效响应为 0，否则为 1。

## 实现要点

**查询构造**：`build_query()` 手工拼装 12 字节 Header + QNAME + QTYPE + QCLASS。
Header 中置 `RD=1` 请求递归、`QDCOUNT=1`；QNAME 按"长度 + 标签"编码，
`sunmi.com` 编码为 `05 73756e6d69 03 636f6d 00`，以 `00`（根标签）结束；
QTYPE=1 表示 A 记录，QCLASS=1 表示 IN。

**响应解析**：先校验长度、事务 ID 与 `QR` 位，确认是本次查询的响应；
再跳过 Question 区域，逐条读取 Answer 的 TYPE / TTL / RDLENGTH / RDATA。
`skip_name()` 负责跳过域名字段，响应中的域名常用 `0xc0` 开头的压缩指针表示，
遇到指针只需前进 2 字节。

**服务器列表**：逐行解析 `/etc/resolv.conf` 中的 `nameserver` 行，
用 `inet_pton(AF_INET, ...)` 过滤，IPv6 地址与注释行会被自动跳过。
Ubuntu 上 `/etc/resolv.conf` 默认指向 systemd-resolved 的 stub（只有 `127.0.0.53`），
需先切换到 `/run/systemd/resolve/resolv.conf` 才能拿到真实的上游 DNS，详见分析文档第 2 节。

**字节序**：DNS 报文按大端序逐字节读写（`read_u16()` / `read_u32()`），
不依赖结构体布局；端口用 `htons` 转换。

**超时与容错**：每台服务器使用独立 socket 和独立事务 ID（`id++`），
通过 `SO_RCVTIMEO` 设置 3 秒接收超时。超时或 `sendto` 失败都只影响当前服务器，
程序继续查询下一台，因此路由器 WAN 口无网络时不会一直阻塞。

三种无网络情况分别对应：DNS Server 为网关时收到 `RCODE=REFUSED`、
DNS Server 为公网地址时 3 秒超时无响应、本机无可用路由时 `sendto` 直接返回
`Network is unreachable`。
