#include "chatclient.h"
#include "protocol.h"

#include <QJsonObject>
#include <QTimer>
#include <QMetaObject>

ChatClient::ChatClient(QObject *parent)
    : QObject(parent), m_socket(new QTcpSocket(this)), m_loggedIn(false)
{
    connect(m_socket, &QTcpSocket::connected, this, &ChatClient::onConnected);
    connect(m_socket, &QTcpSocket::disconnected, this, &ChatClient::onDisconnected);
    connect(m_socket, &QTcpSocket::readyRead, this, &ChatClient::onReadyRead);
    connect(m_socket, &QAbstractSocket::errorOccurred, this, &ChatClient::onError);

    m_heartbeat = new HeartbeatThread(this);
    connect(m_heartbeat, &HeartbeatThread::timeoutDetected, this, &ChatClient::onHeartbeatTimeout);

    // 每 2 秒发一次 ping；服务器回 pong 后由 onReadyRead 把心跳线程 alive 置回
    QTimer *pingTimer = new QTimer(this);
    pingTimer->setInterval(2000);
    connect(pingTimer, &QTimer::timeout, this, &ChatClient::sendPing);
    pingTimer->start();
}

ChatClient::~ChatClient()
{
    m_heartbeat->setAlive(false);
    m_heartbeat->wait(2000);
}

void ChatClient::connectTo(const QString &host, quint16 port, const QString &name)
{
    if (name.isEmpty()) {
        emit message(QString::fromUtf8("请输入昵称"));
        return;
    }
    m_name = name;
    emit status(QString::fromUtf8("正在连接 %1:%2 ...").arg(host).arg(port), false);
    m_socket->abort();
    m_socket->connectToHost(host, port);
}

void ChatClient::disconnectFromServer()
{
    m_loggedIn = false;
    if (m_socket->state() != QAbstractSocket::UnconnectedState) {
        QJsonObject bye;
        bye[QStringLiteral("type")] = QStringLiteral("logout");
        m_socket->write(Proto::frame(bye));
        m_socket->flush();
        m_socket->disconnectFromHost();
    }
    m_heartbeat->setAlive(false);
    if (m_heartbeat->isRunning()) {
        m_heartbeat->requestInterruption();
        m_heartbeat->wait(2000);
    }
}

void ChatClient::sendChat(const QString &to, const QString &content)
{
    if (!m_loggedIn || m_socket->state() != QAbstractSocket::ConnectedState) {
        emit message(QString::fromUtf8("尚未连接服务器，无法发送"));
        return;
    }
    QJsonObject obj;
    obj[QStringLiteral("type")] = QStringLiteral("chat");
    obj[QStringLiteral("to")] = to;
    obj[QStringLiteral("content")] = content;
    m_socket->write(Proto::frame(obj));
}

void ChatClient::sendPing()
{
    if (m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    QJsonObject obj;
    obj[QStringLiteral("type")] = QStringLiteral("ping");
    m_socket->write(Proto::frame(obj));
}

bool ChatClient::isConnected() const
{
    return m_socket->state() == QAbstractSocket::ConnectedState;
}

void ChatClient::onConnected()
{
    // 连接建立后发送登录请求
    QJsonObject login;
    login[QStringLiteral("type")] = QStringLiteral("login");
    login[QStringLiteral("name")] = m_name;
    m_socket->write(Proto::frame(login));
    emit status(QString::fromUtf8("已连接，正在登录..."), true);

    if (!m_heartbeat->isRunning())
        m_heartbeat->start();
}

void ChatClient::onDisconnected()
{
    m_loggedIn = false;
    m_heartbeat->setAlive(false);
    emit status(QString::fromUtf8("已断开连接"), false);
    emit message(QString::fromUtf8("与服务器的连接已断开"));
}

void ChatClient::onReadyRead()
{
    m_buffer.append(m_socket->readAll());
    // 防御异常服务端持续发无换行数据导致内存无限增长
    if (m_buffer.size() > 1024 * 1024) {
        m_buffer.clear();
        emit message(QString::fromUtf8("接收缓冲区异常，已丢弃未解析数据"));
        return;
    }
    int idx;
    while ((idx = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(idx).trimmed();
        m_buffer.remove(0, idx + 1);
        if (line.isEmpty())
            continue;
        QJsonObject obj;
        if (!Proto::parse(line, obj))
            continue;
        handleJson(obj);
    }
}

void ChatClient::handleJson(const QJsonObject &obj)
{
    const QString type = Proto::stringField(obj, "type");

    if (type == QStringLiteral("login_ok")) {
        m_loggedIn = true;
        emit selfName(Proto::stringField(obj, "self"));
        emit userListChanged(Proto::stringListField(obj, "users"));
        emit status(QString::fromUtf8("已连接（%1）").arg(m_name), true);
        emit message(QString::fromUtf8("登录成功，欢迎 %1").arg(m_name));

    } else if (type == QStringLiteral("login_fail")) {
        emit message(QString::fromUtf8("登录失败：") + Proto::stringField(obj, "reason"));
        disconnectFromServer();

    } else if (type == QStringLiteral("user_join")) {
        emit userListChanged(Proto::stringListField(obj, "users"));
        emit message(QString::fromUtf8("「%1」加入了聊天室").arg(Proto::stringField(obj, "name")));

    } else if (type == QStringLiteral("user_leave")) {
        emit userListChanged(Proto::stringListField(obj, "users"));
        emit message(QString::fromUtf8("「%1」离开了聊天室").arg(Proto::stringField(obj, "name")));

    } else if (type == QStringLiteral("chat")) {
        const QString from = Proto::stringField(obj, "from");
        const QString to = Proto::stringField(obj, "to");
        const QString content = Proto::stringField(obj, "content");
        if (to == QStringLiteral("all")) {
            emit message(QString::fromUtf8("%1（广播）：%2").arg(from, content));
        } else if (from == m_name) {
            emit message(QString::fromUtf8("我 -> %1：%2").arg(to, content));
        } else {
            emit message(QString::fromUtf8("%1（私聊我）：%2").arg(from, content));
        }

    } else if (type == QStringLiteral("server_closed")) {
        emit message(QString::fromUtf8("服务器关闭：") + Proto::stringField(obj, "reason"));
        m_socket->disconnectFromHost();

    } else if (type == QStringLiteral("pong")) {
        m_heartbeat->setAlive(true);
    }
}

void ChatClient::onError(QAbstractSocket::SocketError e)
{
    if (e == QAbstractSocket::RemoteHostClosedError)
        return;
    emit message(QString::fromUtf8("连接错误：") + m_socket->errorString());
}

void ChatClient::onHeartbeatTimeout()
{
    emit message(QString::fromUtf8("长时间未收到服务器响应，正在断开..."));
    m_socket->abort();
}
