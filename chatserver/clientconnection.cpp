#include "clientconnection.h"

ClientConnection::ClientConnection(qintptr descriptor, QObject *parent)
    : QObject(parent), m_descriptor(descriptor)
{
}

ClientConnection::~ClientConnection()
{
    // socket 由本对象所属线程创建，deleteLater 保证在该线程被清理
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->deleteLater();
    }
}

void ClientConnection::start()
{
    m_socket = new QTcpSocket(this);
    connect(m_socket, &QTcpSocket::readyRead, this, &ClientConnection::onReadyRead);
    connect(m_socket, &QTcpSocket::disconnected, this, &ClientConnection::onSocketDisconnected);
    connect(m_socket, &QAbstractSocket::errorOccurred, this, &ClientConnection::onSocketError);
    connect(m_socket, &QTcpSocket::bytesWritten, this, &ClientConnection::bytesWritten);

    if (!m_socket->setSocketDescriptor(m_descriptor)) {
        emit errorOccurred(QString::fromUtf8("无法接管套接字描述符"));
        return;
    }
    emit ready();
}

void ClientConnection::onReadyRead()
{
    if (!m_socket)
        return;
    m_buffer.append(m_socket->readAll());

    // 按 '\n' 分帧：解决 TCP 粘包/拆包
    int idx;
    while ((idx = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.left(idx).trimmed();
        m_buffer.remove(0, idx + 1);
        if (!line.isEmpty())
            emit lineReceived(line, this);
    }
    // 防止异常客户端发送超长无换行数据导致内存暴涨
    if (m_buffer.size() > 1024 * 1024)
        m_buffer.clear();
}

void ClientConnection::sendMessage(const QByteArray &payload)
{
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState)
        return;
    m_socket->write(payload);
    m_socket->flush();
}

void ClientConnection::disconnectFromClient()
{
    if (m_socket)
        m_socket->disconnectFromHost();
}

void ClientConnection::onSocketDisconnected()
{
    emit disconnected(this);
}

void ClientConnection::onSocketError(QAbstractSocket::SocketError e)
{
    if (e == QAbstractSocket::RemoteHostClosedError)
        return; // 正常关闭，交给 disconnected 处理
    emit errorOccurred(m_socket ? m_socket->errorString()
                                : QString::fromUtf8("套接字错误"));
}
