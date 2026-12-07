#include "serverwidget.h"

#include <QSpinBox>
#include <QPushButton>
#include <QListWidget>
#include <QTextEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QDateTime>
#include <QFont>

ServerWidget::ServerWidget(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QString::fromUtf8("聊天室服务器 - 实验4"));
    resize(560, 520);

    // ---- 顶部：端口与启动/停止 ----
    m_portSpin = new QSpinBox(this);
    m_portSpin->setObjectName(QStringLiteral("portSpin"));
    m_portSpin->setRange(1024, 65535);
    m_portSpin->setValue(8888);

    m_startBtn = new QPushButton(QString::fromUtf8("启动服务器"), this);
    m_startBtn->setObjectName(QStringLiteral("startBtn"));
    m_stopBtn = new QPushButton(QString::fromUtf8("停止服务器"), this);
    m_stopBtn->setObjectName(QStringLiteral("stopBtn"));
    m_stopBtn->setEnabled(false);

    QHBoxLayout *top = new QHBoxLayout;
    top->addWidget(new QLabel(QString::fromUtf8("监听端口："), this));
    top->addWidget(m_portSpin);
    top->addStretch();
    top->addWidget(m_startBtn);
    top->addWidget(m_stopBtn);

    // ---- 状态栏 ----
    m_status = new QLabel(QString::fromUtf8("状态：未启动"), this);
    m_status->setObjectName(QStringLiteral("statusLabel"));

    // ---- 在线用户列表 ----
    m_userList = new QListWidget(this);
    m_userList->setObjectName(QStringLiteral("userList"));
    QGroupBox *userBox = new QGroupBox(QString::fromUtf8("在线用户"), this);
    QVBoxLayout *userLayout = new QVBoxLayout(userBox);
    userLayout->addWidget(m_userList);

    // ---- 日志 ----
    m_log = new QTextEdit(this);
    m_log->setObjectName(QStringLiteral("logEdit"));
    m_log->setReadOnly(true);
    QFont mono(QString::fromUtf8("Consolas"));
    mono.setPointSize(9);
    m_log->setFont(mono);
    QGroupBox *logBox = new QGroupBox(QString::fromUtf8("运行日志"), this);
    QVBoxLayout *logLayout = new QVBoxLayout(logBox);
    logLayout->addWidget(m_log);

    QHBoxLayout *mid = new QHBoxLayout;
    mid->addWidget(userBox, 1);
    mid->addWidget(logBox, 2);

    QVBoxLayout *main = new QVBoxLayout(this);
    main->addLayout(top);
    main->addWidget(m_status);
    main->addLayout(mid, 1);

    connect(m_startBtn, &QPushButton::clicked, this, [this]() {
        emit startRequested(static_cast<quint16>(m_portSpin->value()));
    });
    connect(m_stopBtn, &QPushButton::clicked, this, &ServerWidget::stopRequested);
}

void ServerWidget::appendLog(const QString &text)
{
    const QString ts = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    m_log->append(QStringLiteral("[%1] %2").arg(ts, text));
}

void ServerWidget::setUserList(const QStringList &users)
{
    m_userList->clear();
    m_userList->addItems(users);
}

void ServerWidget::setStatus(bool running, int clientCount)
{
    if (running)
        m_status->setText(QString::fromUtf8("状态：运行中   在线客户端：%1").arg(clientCount));
    else
        m_status->setText(QString::fromUtf8("状态：未启动"));
    m_startBtn->setEnabled(!running);
    m_stopBtn->setEnabled(running);
    m_portSpin->setEnabled(!running);
}
