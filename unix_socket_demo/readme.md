# Unix Socket 本机进程通信Demo：手写版本

简单的本机 client/server 通信程序demo：`client` 读取终端输入并发送字符串，`server` 使用 pthread 子线程监听并存储数据。

server 主线程支持 `list` 打印已存储字符串，输入 `quit` 退出；
当前为手写版本。

其中`server.c->static int serv_listen(const char *name)` 和 `client.c->static int cli_conn(const char *name)`修改自 **《UNIX环境高级编程》** 17.2节。