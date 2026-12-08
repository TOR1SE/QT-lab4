#include "tcpserver.h"
#include "protocol.h"

#include <QJsonObject>
#include <QDateTime>
#include <QMetaObject>
#include <QTimer>

TcpServer::TcpServer(QObject *parent)
    : QTcpServer(parent), m_running(false)
{
}

TcpServer::~TcpServer()
{
    stop();
}

bool TcpServer::start(quint16 port, QString *err)
{
    if (m_running) {
        if (err) *err = QString::fromUtf8("服务器已经在运行");
        return false;
    }
    if (!listen(QHostAddress::Any, port)) {
        if (err) *err = errorString();
        return false;
    }
    m_running = true;
    emit log(QString::fromUtf8("服务器启动，监听端口 %1").arg(port));
    emit statusChanged(true, 0);
    return true;
}

void TcpServer::stop()
{
    if (!m_running)
        return;
    m_running = false;
    close();
    emit log(QString::fromUtf8("服务器已停止，断开所有客户端"));

    // 先广播 server_closed 给所有客户端（QueuedConnection 投递到各工作线程）
    const QList<ClientConnection *> clients = m_clients;
    for (ClientConnection *c : clients) {
        QJsonObject obj;
        obj[QStringLiteral("type")] = QStringLiteral("server_closed");
        obj[QStringLiteral("reason")] = QString::fromUtf8("服务器已关闭");
        sendTo(c, obj);
    }

    // 给自己留 150ms 让排队消息真正写入 socket，再断开并回收线程。
    // 直接 quit() 工作线程会丢掉尚未执行的 queued 调用，导致客户端收不到关闭通知。
    QTimer::singleShot(150, this, [this, clients]() {
        for (ClientConnection *c : clients)
            removeClient(c, QString::fromUtf8("服务器关闭"));
    });

    emit statusChanged(false, 0);
    emit userListChanged(QStringList());
}

void TcpServer::incomingConnection(qintptr descriptor)
{
    // 创建连接对象与其专属线程；对象 moveToThread 后所有 socket 操作都在该线程执行
    QThread *thread = new QThread(this);
    ClientConnection *conn = new ClientConnection(descriptor); // 无父对象，跨线程

    conn->moveToThread(thread);

    connect(thread, &QThread::started, conn, &ClientConnection::start);
    connect(conn, &ClientConnection::lineReceived, this, &TcpServer::onLine);
    connect(conn, &ClientConnection::disconnected, this, &TcpServer::onClientDisconnected);
    connect(conn, &ClientConnection::errorOccurred, this, &TcpServer::onClientError);
    // socket 真正断开后再结束线程，避免先 quit() 丢掉排队中的写操作
    connect(conn, &ClientConnection::disconnected, thread, &QThread::quit);

    // 线程结束后清理对象与线程 itself
    connect(thread, &QThread::finished, conn, &QObject::deleteLater);
    connect(conn, &QObject::destroyed, thread, &QObject::deleteLater);

    m_threads.insert(conn, thread);
    {
        QMutexLocker locker(&m_mutex);
        m_clients.append(conn);
    }
    thread->start();

    emit log(QString::fromUtf8("新连接接入（描述符 %1），已分配工作线程").arg(descriptor));
    emit statusChanged(true, m_clients.size());
}

void TcpServer::onLine(const QByteArray &line, ClientConnection *who)
{
    QJsonObject obj;
    if (!Proto::parse(line, obj)) {
        emit log(QString::fromUtf8("收到非法 JSON，已忽略"));
        return;
    }
    const QString type = Proto::stringField(obj, "type");
    if (type == QStringLiteral("login"))
        handleLogin(obj, who);
    else if (type == QStringLiteral("chat"))
        handleChat(obj, who);
    else if (type == QStringLiteral("ping")) {
        QJsonObject pong;
        pong[QStringLiteral("type")] = QStringLiteral("pong");
        sendTo(who, pong);
    }
    else if (type == QStringLiteral("logout")) {
        // 客户端主动断开前先发 logout，这里显式走一次正常退出流程
        emit log(QString::fromUtf8("用户「%1」请求退出").arg(who->name()));
        removeClient(who, QString::fromUtf8("客户端主动退出"));
    }
    else
        emit log(QString::fromUtf8("未知消息类型：%1").arg(type));
}

void TcpServer::handleLogin(const QJsonObject &obj, ClientConnection *who)
{
    const QString name = Proto::stringField(obj, "name").trimmed();
    if (name.isEmpty()) {
        QJsonObject rej;
        rej[QStringLiteral("type")] = QStringLiteral("login_fail");
        rej[QStringLiteral("reason")] = QString::fromUtf8("昵称为空");
        sendTo(who, rej);
        return;
    }

    // 重名检测（在锁内完成，避免并发登录重名）
    bool dup = false;
    {
        QMutexLocker locker(&m_mutex);
        for (ClientConnection *c : m_clients) {
            if (c != who && c->name() == name) { dup = true; break; }
        }
        if (!dup)
            who->setName(name);
    }
    if (dup) {
        QJsonObject rej;
        rej[QStringLiteral("type")] = QStringLiteral("login_fail");
        rej[QStringLiteral("reason")] = QString::fromUtf8("昵称已被占用，请换一个");
        sendTo(who, rej);
        emit log(QString::fromUtf8("登录失败：昵称「%1」重复").arg(name));
        return;
    }

    who->setObjectName(name); // 便于调试查看
    emit log(QString::fromUtf8("用户「%1」登录成功").arg(name));

    // 给登录者回执 + 当前用户列表
    QJsonObject ack;
    ack[QStringLiteral("type")] = QStringLiteral("login_ok");
    ack[QStringLiteral("self")] = name;
    ack[QStringLiteral("users")] = Proto::toJsonArray(namesSnapshot());
    sendTo(who, ack);

    // 广播新用户加入事件
    QJsonObject join;
    join[QStringLiteral("type")] = QStringLiteral("user_join");
    join[QStringLiteral("name")] = name;
    join[QStringLiteral("users")] = Proto::toJsonArray(namesSnapshot());
    broadcast(Proto::frame(join));

    emitUserList();
}

void TcpServer::handleChat(const QJsonObject &obj, ClientConnection *who)
{
    if (who->name().isEmpty()) {
        emit log(QString::fromUtf8("未登录用户尝试发消息，已忽略"));
        return;
    }
    const QString to = Proto::stringField(obj, "to");
    const QString content = Proto::stringField(obj, "content");
    if (content.isEmpty())
        return;

    QJsonObject msg;
    msg[QStringLiteral("type")] = QStringLiteral("chat");
    msg[QStringLiteral("from")] = who->name();
    msg[QStringLiteral("to")] = to;
    msg[QStringLiteral("content")] = content;
    msg[QStringLiteral("time")] = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    const QByteArray payload = Proto::frame(msg);

    if (to == QStringLiteral("all")) {
        emit log(QString::fromUtf8("广播：%1 -> 所有人：%2").arg(who->name(), content));
        broadcast(payload); // 广播包含发送者自己，客户端按 from 区分显示
    } else {
        emit log(QString::fromUtf8("私聊：%1 -> %2：%3").arg(who->name(), to, content));
        bool found = false;
        QMutexLocker locker(&m_mutex);
        for (ClientConnection *c : m_clients) {
            if (c->name() == to || c->name() == who->name()) {
                QMetaObject::invokeMethod(c, "sendMessage", Qt::QueuedConnection,
                                          Q_ARG(QByteArray, payload));
                if (c->name() == to)
                    found = true;
            }
        }
        if (!found)
            emit log(QString::fromUtf8("私聊目标「%1」不在线，仅发送者收到回显").arg(to));
    }
}

void TcpServer::broadcast(const QByteArray &payload, ClientConnection *except)
{
    QMutexLocker locker(&m_mutex);
    for (ClientConnection *c : m_clients) {
        if (c == except)
            continue;
        QMetaObject::invokeMethod(c, "sendMessage", Qt::QueuedConnection,
                                  Q_ARG(QByteArray, payload));
    }
}

void TcpServer::sendTo(ClientConnection *who, const QJsonObject &obj)
{
    if (!who)
        return;
    QMetaObject::invokeMethod(who, "sendMessage", Qt::QueuedConnection,
                              Q_ARG(QByteArray, Proto::frame(obj)));
}

void TcpServer::removeClient(ClientConnection *who, const QString &reason)
{
    if (!who)
        return;

    QString name;
    {
        QMutexLocker locker(&m_mutex);
        if (!m_clients.contains(who))
            return;
        name = who->name();
        m_clients.removeAll(who);
    }

    emit log(QString::fromUtf8("用户「%1」离开（%2）").arg(name.isEmpty() ? QString::fromUtf8("未登录") : name, reason));

    // 把连接对象从其线程中移出并结束线程。
    // 这里用 BlockingQueuedConnection：主线程等工作线程把 socket 关闭执行完再往下走。
    // 之前用 QueuedConnection + 立即 quit()，队列里的关闭调用有可能被丢掉，
    // 表现是客户端收到了 server_closed 但连接没干净地断开。
    QThread *thread = m_threads.value(who, nullptr);
    if (thread) {
        m_threads.remove(who);
        if (thread->isRunning()) {
            QMetaObject::invokeMethod(who, "disconnectFromClient", Qt::BlockingQueuedConnection);
        }
        // socket 断开的 disconnected 信号已经会触发 thread->quit()，这里再调用一次兜底
        thread->quit();
        if (!thread->wait(3000)) {
            emit log(QString::fromUtf8("警告：工作线程 3 秒内未退出，强制结束"));
            thread->terminate();
            thread->wait();
        }
    } else {
        who->deleteLater();
    }

    // 广播用户离开 + 刷新列表
    if (!name.isEmpty()) {
        QJsonObject leave;
        leave[QStringLiteral("type")] = QStringLiteral("user_leave");
        leave[QStringLiteral("name")] = name;
        leave[QStringLiteral("users")] = Proto::toJsonArray(namesSnapshot());
        broadcast(Proto::frame(leave));
    }
    emit statusChanged(m_running, m_clients.size());
    emitUserList();
}

void TcpServer::onClientDisconnected(ClientConnection *who)
{
    removeClient(who, QString::fromUtf8("客户端断开"));
}

void TcpServer::onClientError(const QString &msg)
{
    emit log(QString::fromUtf8("连接错误：%1").arg(msg));
}

QStringList TcpServer::namesSnapshot() const
{
    QStringList names;
    QMutexLocker locker(&m_mutex);
    for (ClientConnection *c : m_clients) {
        if (!c->name().isEmpty())
            names.append(c->name());
    }
    names.sort(Qt::CaseInsensitive);
    return names;
}

void TcpServer::emitUserList()
{
    emit userListChanged(namesSnapshot());
}
