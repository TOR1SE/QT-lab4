#include "serverwidget.h"
#include "tcpserver.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QTimer>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    // 辅助调试：--auto-start <port> 让服务器启动后立即监听，便于自动化测试
    QCommandLineParser parser;
    parser.addOption(QCommandLineOption(QStringLiteral("auto-start"),
                                        QString::fromUtf8("启动后立即监听指定端口"),
                                        QStringLiteral("port")));
    parser.addOption(QCommandLineOption(QStringLiteral("auto-stop"),
                                        QString::fromUtf8("启动后指定毫秒调用 stop()（测试服务器关闭通知）"),
                                        QStringLiteral("ms")));
    parser.process(a);

    ServerWidget w;
    TcpServer server;

    // 界面 -> 服务器
    QObject::connect(&w, &ServerWidget::startRequested, &server, [&](quint16 port) {
        QString err;
        if (!server.start(port, &err))
            w.appendLog(QString::fromUtf8("启动失败：") + err);
    });
    QObject::connect(&w, &ServerWidget::stopRequested, &server, &TcpServer::stop);

    // 服务器 -> 界面
    QObject::connect(&server, &TcpServer::log, &w, &ServerWidget::appendLog);
    QObject::connect(&server, &TcpServer::userListChanged, &w, &ServerWidget::setUserList);
    QObject::connect(&server, &TcpServer::statusChanged, &w, &ServerWidget::setStatus);

    if (parser.isSet(QStringLiteral("auto-start"))) {
        bool ok = false;
        quint16 port = static_cast<quint16>(parser.value(QStringLiteral("auto-start")).toUInt(&ok));
        if (ok && port > 0) {
            QString err;
            if (!server.start(port, &err))
                w.appendLog(QString::fromUtf8("自动启动失败：") + err);
        }
    }
    if (parser.isSet(QStringLiteral("auto-stop"))) {
        bool ok = false;
        int ms = parser.value(QStringLiteral("auto-stop")).toInt(&ok);
        if (ok && ms > 0)
            QTimer::singleShot(ms, &server, &TcpServer::stop);
    }

    w.show();
    return a.exec();
}
