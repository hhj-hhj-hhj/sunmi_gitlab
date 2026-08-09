# ARP 请求与响应（RAW Socket）

用 `AF_PACKET + SOCK_RAW` 在数据链路层直接收发完整以太网帧，手工构造并解析 ARP 报文，
打印报文中的 IP/MAC 对应关系。既能主动发起 ARP 请求，也能作为响应端应答别人的请求。

运行结果与抓包的逐字段分析见 [输出与分析.md](输出与分析.md)。

## 目录

```
arp_demo.c   代码
Makefile     编译脚本
tmp/         抓包文件存放目录
```

## 编译

```bash
make
make clean
```

## 运行

RAW Socket 需要 `CAP_NET_RAW` 权限，必须以 root 运行。

```bash
sudo ./arp_demo request <网卡> <目标 IP>   
sudo ./arp_demo reply   <网卡>             
```


输出形如：

```
发送 ARP 请求
发送方: 10.10.0.1 -> 22:75:80:8c:24:aa
目标方: 10.10.0.2 -> 00:00:00:00:00:00

接收 ARP 响应
发送方: 10.10.0.2 -> 3e:6c:12:51:07:58
目标方: 10.10.0.1 -> 22:75:80:8c:24:aa
```

请求端等待响应的超时为 3 秒（`REPLY_TIMEOUT_SEC`），超时后打印提示并退出。
响应端为持续监听，用 `Ctrl+C` 结束。

## 实现要点

**报文结构**：`struct arp_packet` 用 `__attribute__((packed))` 禁止字段间填充，
保证内存布局与网络字节流完全一致，共 42 字节（14 字节以太网头 + 28 字节 ARP）。
发送时补零到以太网最小帧长 60 字节。

**获取本机信息**：用 `ioctl` 的 `SIOCGIFINDEX`、`SIOCGIFHWADDR`、`SIOCGIFADDR`
分别查询网卡索引、MAC 和 IP，无需硬编码。

**字节序**：所有多字节字段（`ar_hrd`、`ar_pro`、`ar_op`、`h_proto`）都用 `htons`
转为网络序发送，用 `ntohs` 转回主机序解析。

**收包过滤**：socket 创建时用 `htons(ETH_P_ARP)` 只接收 ARP；`bind` 到指定网卡后
只在该网卡上收发。收包时还需跳过 `sll_pkttype == PACKET_OUTGOING` 的报文，
否则会把本机刚发出的包当成对端的回应。

为避免内核抢先回应，让本程序完成回应，测试使用两个网络命名空间 + veth 搭建了隔离环境，同时关闭内核应答。
