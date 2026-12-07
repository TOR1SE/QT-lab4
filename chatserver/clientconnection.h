#ifndef CLIENTCONNECTION_H
#define CLIENTCONNECTION_H

#include <QObject>
#include <QPointer>
#include <QTcpSocket>

// 每个客户端连接对应一个 ClientConnection 对象，它被 moveToThread 到独立线程。
// 所有对 socket 的操作都在这个对象所属线程内完成（QObject 的线程亲和性）。
// 对外只暴露信号/槽，跨线程通过 QueuedConnection 通信。
class ClientConnection : public QObject
{
    Q_OBJECT
public:
    // descriptor 由主线程拿到，socket 在本对象所属线程里 setSocketDescriptor
    explicit ClientConnection(qintptr descriptor, QObject *parent = nullptr);
    ~ClientConnection() override;

    QString name() const { return m_name; }
    void setName(const QString &name) { m_name = name; }

public slots:
    void start();                       // 线程启动后调用，绑定 socket 信号
    void sendMessage(const QByteArray &payload); // 排队到本线程执行真正的 write
    void disconnectFromClient();        // 主动断开（服务器关闭/踢出）

signals:
    void ready();                       // socket 已就绪
    void lineReceived(const QByteArray &line, ClientConnection *who);
    void disconnected(ClientConnection *who);
    void errorOccurred(const QString &msg);
    void bytesWritten(qint64 n);

private slots:
    void onReadyRead();
    void onSocketDisconnected();
    void onSocketError(QAbstractSocket::SocketError e);

private:
    qintptr m_descriptor;
    QPointer<QTcpSocket> m_socket;
    QByteArray m_buffer;
    QString m_name;
};

#endif // CLIENTCONNECTION_H
