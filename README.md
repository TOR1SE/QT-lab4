# 聊天室（Qt 多线程实验 4）

基于 C/S 模型的多用户聊天室，支持广播、私聊、在线用户列表、异常断线检测。

## 运行

1. 用 Qt Creator 打开根目录 `CMakeLists.txt`，分别构建 `chatserver` 和 `chatclient` 两个 target。
2. 先启动 `chatserver`，点「启动服务器」（默认端口 8888）。
3. 启动多个 `chatclient`，填写昵称后连接 127.0.0.1:8888。
4. 在输入框发消息；下拉框选「所有人（广播）」或某个在线用户（私聊）。

## 命令行调试参数（仅服务器）

- `--auto-start <端口>`：启动后立即监听，便于自动化测试。
- `--auto-stop <毫秒>`：启动后指定毫秒调用停止逻辑，用于验证服务器关闭通知。

## 目录结构

- `chatserver/`：服务器端。QTcpServer 继承类接受连接，每个客户端分配一个工作线程（`moveToThread` 方式）。
- `chatclient/`：客户端。QTcpSocket 异步收发（不阻塞界面），另有一个继承 QThread 的心跳线程检测掉线。
- `protocol.h`（两个子工程各一份）：基于行的 JSON 消息协议，解决 TCP 粘包。
- `screenshots/`：运行界面截图。

## 两种多线程实现方式

1. `moveToThread`：服务器端 `ClientConnection` 对象移到独立 QThread，socket 操作在该线程内完成，跨线程用 QueuedConnection 信号槽。
2. 继承 `QThread` 重写 `run()`：客户端 `HeartbeatThread` 周期性检测与服务器的连接状态。
