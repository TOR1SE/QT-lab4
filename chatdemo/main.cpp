// 演示驱动：一个进程里跑真实的服务器 + 3 个真实客户端，走真实 socket 通信。
// 输入动作由 QTimer 逐字符发按键事件驱动，速度按正常人手节奏（约 7 字/秒）。
// 画面里出现的每一条消息、每一次列表变化都是程序真实运行的结果。
#include <QApplication>
#include <QTimer>
#include <QPushButton>
#include <QLineEdit>
#include <QComboBox>
#include <QDateTime>
#include <QFile>
#include <QDir>
#include <QKeyEvent>
#include <QMetaObject>
#include <functional>

#include "serverwidget.h"
#include "tcpserver.h"
#include "clientwidget.h"
#include "chatclient.h"

struct Step { int delay; std::function<void()> fn; };

class DemoRunner : public QObject
{
    Q_OBJECT
public:
    QList<Step> steps;
    int idx = 0;
    QFile logFile;

    void add(int delayMs, std::function<void()> fn) { steps.append({delayMs, fn}); }

    void run()
    {
        if (!logFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
            // 日志目录不存在时退到系统临时目录，不阻断演示
            logFile.setFileName(QDir::temp().filePath(QStringLiteral("qtlab4-demo.log")));
            (void)logFile.open(QIODevice::WriteOnly | QIODevice::Text);
        }
        next();
    }

    void next()
    {
        if (idx >= steps.size()) {
            logFile.write(QString("[%1] 演示结束\n")
                          .arg(QDateTime::currentDateTime().toString("HH:mm:ss")).toUtf8());
            logFile.close();
            QTimer::singleShot(2500, qApp, &QApplication::quit);
            return;
        }
        Step s = steps[idx++];
        QTimer::singleShot(s.delay, this, [this, s]() {
            logFile.write(QString("[%1] step %2\n")
                          .arg(QDateTime::currentDateTime().toString("HH:mm:ss"))
                          .arg(idx - 1).toUtf8());
            logFile.flush();
            s.fn();
            next();
        });
    }
};

// 逐字符把文本敲进 QLineEdit（真实按键事件，Qt 按正常输入处理）
static void typeInto(QLineEdit *edit, const QString &text)
{
    for (int i = 0; i < text.size(); ++i) {
        QString ch = text.at(i);
        QKeyEvent press(QEvent::KeyPress, 0, Qt::NoModifier, ch);
        QCoreApplication::sendEvent(edit, &press);
        QKeyEvent release(QEvent::KeyRelease, 0, Qt::NoModifier, ch);
        QCoreApplication::sendEvent(edit, &release);
    }
}

// 把一段文字拆成逐字符步骤，每字符约 140ms（约 7 字/秒，正常打字速度）
static void addTyping(DemoRunner *r, QLineEdit *edit, const QString &text)
{
    for (int i = 0; i < text.size(); ++i) {
        QString ch = text.at(i);
        int d = 140;
        if (ch == "，" || ch == "。" || ch == "！" || ch == "？" || ch == "：")
            d = 320;  // 标点后自然停顿
        else if (i % 7 == 6)
            d = 240;  // 偶尔停顿，像人在想
        r->add(d, [edit, ch]() { typeInto(edit, ch); });
    }
}

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    const QString logPath = QStringLiteral("C:/Windows/Temp/qtvid/demo.log");
    QFile f(logPath);
    if (f.exists()) f.remove();

    // ---- 真实服务器 ----
    ServerWidget serverWin;
    TcpServer server;
    QObject::connect(&serverWin, &ServerWidget::startRequested, &server, [&](quint16 port) {
        QString err;
        if (!server.start(port, &err)) serverWin.appendLog("启动失败：" + err);
    });
    QObject::connect(&serverWin, &ServerWidget::stopRequested, &server, &TcpServer::stop);
    QObject::connect(&server, &TcpServer::log, &serverWin, &ServerWidget::appendLog);
    QObject::connect(&server, &TcpServer::userListChanged, &serverWin, &ServerWidget::setUserList);
    QObject::connect(&server, &TcpServer::statusChanged, &serverWin, &ServerWidget::setStatus);

    // ---- 三套真实客户端 ----
    struct Peer { ClientWidget win; ChatClient client; QString name; };
    Peer peers[3];
    for (int i = 0; i < 3; ++i) {
        QObject::connect(&peers[i].win, &ClientWidget::connectRequested,
                         &peers[i].client, &ChatClient::connectTo);
        QObject::connect(&peers[i].win, &ClientWidget::disconnectRequested,
                         &peers[i].client, &ChatClient::disconnectFromServer);
        QObject::connect(&peers[i].win, &ClientWidget::chatMessage,
                         &peers[i].client, &ChatClient::sendChat);
        QObject::connect(&peers[i].client, &ChatClient::message,
                         &peers[i].win, &ClientWidget::appendMessage);
        QObject::connect(&peers[i].client, &ChatClient::userListChanged,
                         &peers[i].win, &ClientWidget::setUserList);
        QObject::connect(&peers[i].client, &ChatClient::status,
                         &peers[i].win, &ClientWidget::setStatus);
        QObject::connect(&peers[i].client, &ChatClient::selfName,
                         &peers[i].win, &ClientWidget::setSelfName);
    }

    // ---- 窗口布局（物理像素，屏幕 2560x1600）----
    serverWin.setWindowFlags(serverWin.windowFlags() | Qt::WindowStaysOnTopHint);
    serverWin.move(10, 10);
    serverWin.resize(760, 640);
    serverWin.show();

    int pos[3][4] = {{790, 10, 850, 640}, {10, 670, 850, 640}, {880, 670, 850, 640}};
    for (int i = 0; i < 3; ++i) {
        peers[i].win.setWindowFlags(peers[i].win.windowFlags() | Qt::WindowStaysOnTopHint);
        peers[i].win.move(pos[i][0], pos[i][1]);
        peers[i].win.resize(pos[i][2], pos[i][3]);
        peers[i].win.show();
    }

    // ---- 取控件 ----
    QPushButton *startBtn = serverWin.findChild<QPushButton *>("startBtn");
    QPushButton *stopBtn = serverWin.findChild<QPushButton *>("stopBtn");
    QLineEdit *nameEdits[3];
    QPushButton *connectBtns[3], *sendBtns[3];
    QLineEdit *inputs[3];
    QComboBox *targets[3];
    for (int i = 0; i < 3; ++i) {
        nameEdits[i] = peers[i].win.findChild<QLineEdit *>("nameEdit");
        connectBtns[i] = peers[i].win.findChild<QPushButton *>("connectBtn");
        sendBtns[i] = peers[i].win.findChild<QPushButton *>("sendBtn");
        inputs[i] = peers[i].win.findChild<QLineEdit *>("inputEdit");
        targets[i] = peers[i].win.findChild<QComboBox *>("targetCombo");
    }

    DemoRunner runner;
    runner.logFile.setFileName(logPath);

    QString names[3] = {"爱丽丝", "鲍勃", "卡萝"};

    // 0. 起始停留，让画面先露出来
    runner.add(1800, []() {});

    // 1. 启动服务器
    runner.add(600, [&]() { startBtn->click(); });
    runner.add(1200, []() {});

    // 2. 三个客户端依次敲昵称并连接
    for (int i = 0; i < 3; ++i) {
        runner.add(500, [&, i]() { peers[i].win.raise(); });
        addTyping(&runner, nameEdits[i], names[i]);
        runner.add(350, [&, i]() { connectBtns[i]->click(); });
        runner.add(1500, []() {});  // 等登录完成、列表刷新
    }
    runner.add(1500, []() {});

    // 3. 广播：爱丽丝发一句
    runner.add(600, [&]() { peers[0].win.raise(); });
    addTyping(&runner, inputs[0], "大家好，我是爱丽丝");
    runner.add(400, [&]() { sendBtns[0]->click(); });
    runner.add(1600, []() {});

    // 4. 广播：鲍勃回一句
    runner.add(600, [&]() { peers[1].win.raise(); });
    addTyping(&runner, inputs[1], "爱丽丝你好，我是鲍勃");
    runner.add(400, [&]() { sendBtns[1]->click(); });
    runner.add(1600, []() {});

    // 5. 私聊：爱丽丝选鲍勃，单独发一条
    runner.add(500, [&]() {
        peers[0].win.raise();
        int idx = targets[0]->findText("鲍勃");
        if (idx >= 0) targets[0]->setCurrentIndex(idx);
    });
    addTyping(&runner, inputs[0], "这句只发给鲍勃");
    runner.add(400, [&]() { sendBtns[0]->click(); });
    runner.add(1600, []() {});

    // 6. 卡萝主动退出，列表变化
    runner.add(500, [&]() {
        peers[2].win.raise();
        QPushButton *disc = peers[2].win.findChild<QPushButton *>("disconnectBtn");
        if (disc) disc->click();
    });
    runner.add(2200, []() {});

    // 7. 异常场景：爱丽丝那边直接 abort 掉线（模拟客户端异常断开）
    runner.add(500, [&]() {
        peers[0].win.raise();
        peers[0].client.disconnectFromServer();
    });
    runner.add(2200, []() {});

    // 8. 服务器停止（server_closed 通知）
    runner.add(500, [&]() {
        serverWin.raise();
        stopBtn->click();
    });
    runner.add(2500, []() {});

    QTimer::singleShot(300, &runner, &DemoRunner::run);
    return a.exec();
}

#include "main.moc"
