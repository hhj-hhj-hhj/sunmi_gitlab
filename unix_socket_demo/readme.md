# Unix Socket 多线程通信示例

简单的本机 client/server 通信程序demo：`client` 读取终端输入并发送字符串，`server` 使用 pthread 子线程监听并存储数据。

server 主线程支持 `list` 打印已存储字符串，输入 `quit` 退出；共享数据通过互斥锁保证线程安全。项目提交手写版本和 AI 生成版本，手写版本先完成并提交。