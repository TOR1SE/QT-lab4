#ifndef TCPSERVER_H
#define TCPSERVER_H

#include <QObject>
#include <QTcpServer>
#include <QMutex>
#include <QHostAddress>
#include <QHash>
#include <QList>
#include <QThread>

#include "clientconnection.h"

// 服务器主控对象， living 在主线程。
// 负责：接受连接、为每个连接分配线程、维护在线用户表、按 JSON 协议分发消息。
class TcpServer : public QTcpServer
{
    Q_OBJECT
public:
    explicit TcpServer(QObject *parent = nullptr);
    ~TcpServer() override;

    bool start(quint16 port, QString *err = nullptr);
    void stop();

signals:
    void log(const QString &text);
    void userListChanged(const QStringList &users);
    void statusChanged(bool running, int clientCount);

protected:
    // 收到新连接时由 Qt 调用；直接拿到描述符，交给工作线程里的 socket
    void incomingConnection(qintptr descriptor) override;

private slots:
    void onLine(const QByteArray &line, ClientConnection *who);
    void onClientDisconnected(ClientConnection *who);
    void onClientError(const QString &msg);

private:
    void handleLogin(const QJsonObject &obj, ClientConnection *who);
    void handleChat(const QJsonObject &obj, ClientConnection *who);
    void broadcast(const QByteArray &payload, ClientConnection *except = nullptr);
    void sendTo(ClientConnection *who, const QJsonObject &obj);
    void removeClient(ClientConnection *who, const QString &reason);
    QStringList namesSnapshot() const;
    void emitUserList();

private:
    QHash<ClientConnection *, QThread *> m_threads;
    QList<ClientConnection *> m_clients;   // 受 m_mutex 保护
    mutable QMutex m_mutex;
    bool m_running;
};

#endif // TCPSERVER_H
