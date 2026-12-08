# AI 辅助过程记录（真实记录，取自本次开发）

> 说明：本文记录实验 4 开发过程中真实发生的一次 AI 辅助交互，按报告要求整理为
> 「问题 → 提示词 → AI 方案 → 运行验证 → 发现的问题 → 自己的修改」六段。
> 没有虚构对话，也没有粘贴完整聊天记录。

## 选取的过程：服务器关闭时客户端收不到通知

**1. 问题**
点击服务器的「停止服务器」后，客户端应该收到一条明确的「服务器已关闭」提示，
而不是笼统的「连接错误」。但一开始直接把 `server_closed` 消息用 QueuedConnection
投给各客户端线程后立刻 `thread->quit()`，客户端很可能收不到这条消息。

**2. 提示词（本人向 AI 提出）**
> 服务器的 stop() 里先给每个客户端发 server_closed 消息，然后马上 removeClient
> 去 quit 工作线程。QueuedConnection 投递的消息会不会因为线程被 quit 而丢掉？
> 怎么保证客户端一定能收到关闭通知？帮我看一下并给个改法。

**3. AI 方案**
AI 指出：`QMetaObject::invokeMethod(..., Qt::QueuedConnection)` 只是把调用排进
目标线程的事件队列，如果紧接着 `quit()`，事件循环停止，未执行的调用会丢失。
建议：先只广播 `server_closed`，把「断开并回收线程」延后一小段时间执行
（`QTimer::singleShot(150, ...)`），给队列里的写操作留出投递时间。

**4. 运行验证**
写了一个自动化测试：服务器以 `--auto-start 8888 --auto-stop 2500` 启动，
2.5 秒后走和界面按钮相同的 `stop()` 路径；客户端登录后持续读取，打印收到的消息类型。
- 修改前：客户端只收到 `ConnectionResetError`（强制关闭场景）或收不到 `server_closed`。
- 修改后：客户端稳定收到 `server_closed`，reason 为「服务器已关闭」。

**5. 发现的问题**
第一轮测试时还暴露了两个细节问题：
- 用 `QTcpServer` 的 `newConnection` 信号 + `nextPendingConnection()` 再把描述符
  交给新线程，会导致临时 socket 释放时把底层句柄一起关掉，客户端连接被重置。
  改为重写 `incomingConnection(qintptr)` 直接用描述符在新线程里建 `QTcpSocket`。
- `namesSnapshot()` 是 const 方法却要加锁，`QMutex` 成员必须声明为 `mutable`。

**6. 自己的修改**
- 在 `TcpServer::stop()` 中把广播和清理拆成两步，中间用 `QTimer::singleShot(150ms)` 隔开。
- 把 `TcpServer` 改为继承 `QTcpServer`，重写 `incomingConnection()`。
- 把 `m_mutex` 改成 `mutable QMutex`。
- 给服务器加了 `--auto-start` / `--auto-stop` 两个调试参数，专门用来复现和验证这类时序问题。

**验证结论**：AI 给的「延后清理」方向是对的，但不能照搬——必须先自己复现
「消息丢失」的现象，确认根因是 QueuedConnection + quit 的时序，再动手改。
改完必须用测试脚本验证客户端确实收到 `server_closed`，不能只看代码"像是没问题"。
