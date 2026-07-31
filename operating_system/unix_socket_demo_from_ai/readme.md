# Unix Socket 本机进程通信：AI 生成版本

本目录为 AI 生成版本。`client` 读取终端输入，并通过 Unix Domain Socket 将字符串发送给 `server`。

## 程序结构

- `server` 主线程读取终端命令：`list` 打印已存储字符串，`quit` 退出。
- `server` 创建一个 pthread 子线程，负责监听 Socket、接收 client 消息并保存。
- 消息列表和计数由同一个 pthread 互斥锁保护。
- client 和 server 使用换行符划分消息，能够处理 Unix 字节流的粘包和拆包。
- 最多保存 100 条消息，每条消息最多 255 字节；超长消息不会保存。
- 子线程使用短时间 `poll` 等待，server 退出时无需强制取消线程。

## 构建

请在本目录执行：

```bash
make
```

生成 `client` 和 `server` 两个可执行文件。

## 运行

Socket 路径为相对于当前工作目录的 `./tmp/unix_socket.sock`，因此 client 和 server 都应从本目录启动。

终端一：

```bash
./server
```

终端二：

```bash
./client
```

在 client 中每输入一行就会发送一条消息。输入 `quit` 只退出当前 client，不会关闭 server。

在 server 中输入：

- `list`：打印已经接收并保存的字符串列表。
- `quit`：停止接收线程、删除 Socket 文件并退出 server。

server 可以在一个 client 退出后继续接受下一个 client。该作业使用一个接收子线程，因此多个 client 的连接由 server 顺序处理。

## 清理

```bash
make clean
```

该命令删除本目录生成的可执行文件和运行时 Socket 文件。