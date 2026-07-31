# Unix Socket 本机进程通信Demo：手写版本

简单的本机 client/server 通信程序demo：`client` 读取终端输入并发送字符串，`server` 使用 pthread 子线程监听并存储数据。

server 主线程支持 `list` 打印已存储字符串，输入 `quit` 退出；
当前为手写版本。

其中`server.c->static int serv_listen(const char *name)` 和 `client.c->static int cli_conn(const char *name)`修改自 **《UNIX环境高级编程》** 17.2节。

## 测试样例

### 测试前置条件

使用 `make clean && make` 编译，编译过程无警告、无错误。

### 测试用例 1：发送字符串 `hello unix socket`

**client 输出：**

```text
已连接到 server。
输入字符串，每行发送一次；输入 quit 退出 client。
hello unix socket
quit
client 退出
```

**server 输出：**

```text
client connected
收到客户端消息: hello unix socket
client disconnected
```

### 测试用例 2：发送字符串 `pthread mutex works`

**client 输出：**

```text
已连接到 server。
输入字符串，每行发送一次；输入 quit 退出 client。
pthread mutex works
quit
client 退出
```

**server 输出：**

```text
client connected
收到客户端消息: pthread mutex works
client disconnected

list
字符串列表长度为: 2
1. hello unix socket
2. pthread mutex works
quit
关闭服务器
```

## 完成情况与不足

本手写版本完成了所要求的功能：client 能读取终端输入并通过 Unix Socket 发送字符串；server 使用 pthread 创建子线程监听并接收 client 发来的字符串，主线程支持使用 `list` 打印已存储字符串、使用 `quit` 退出；多线程访问共享字符串列表时使用互斥锁保证线程安全。

目前的不足是 server 同一时刻只能接收并处理一个客户端。若要一次性管理多个客户端，可以配合 `select`、`poll` 或 `epoll`，并使用更多线程，甚至使用线程池进行处理。
