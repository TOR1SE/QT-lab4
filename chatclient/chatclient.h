#ifndef CHATCLIENT_H
#define CHATCLIENT_H

#include <QObject>
#include <QTcpSocket>
#include <QByteArray>

#include "heartbeatthread.h"

// 客户端网络层，living 在主线程。QTcpSocket 用异步信号槽收发，不阻塞 UI。
// 另有一个继承 QThread 的心跳线程检测掉线。
class ChatClient : public QObject
{
    Q_OBJECT
public:
    explicit ChatClient(QObject *parent = nullptr);
    ~ChatClient() override;

    void connectTo(const QString &host, quint16 port, const QString &name);
    void disconnectFromServer();
    void sendChat(const QString &to, const QString &content);
    bool isConnected() const;

signals:
    void message(const QString &text);
    void userListChanged(const QStringList &users);
    void status(const QString &text, bool connected);
    void selfName(const QString &name);

private slots:
    void onConnected();
    void onDisconnected();
    void onReadyRead();
    void onError(QAbstractSocket::SocketError e);
    void onHeartbeatTimeout();
    void sendPing();

private:
    void handleJson(const QJsonObject &obj);

private:
    QTcpSocket *m_socket;
    QByteArray m_buffer;
    QString m_name;
    bool m_loggedIn;
    HeartbeatThread *m_heartbeat;
};

#endif // CHATCLIENT_H
