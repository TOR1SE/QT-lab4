#include "clientwidget.h"

#include <QLineEdit>
#include <QSpinBox>
#include <QPushButton>
#include <QListWidget>
#include <QTextEdit>
#include <QComboBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QDateTime>
#include <QFont>

ClientWidget::ClientWidget(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QString::fromUtf8("聊天室客户端 - 实验4"));
    resize(680, 520);

    // ---- 连接区 ----
    m_hostEdit = new QLineEdit(QStringLiteral("127.0.0.1"), this);
    m_hostEdit->setObjectName(QStringLiteral("hostEdit"));
    m_portSpin = new QSpinBox(this);
    m_portSpin->setObjectName(QStringLiteral("portSpin"));
    m_portSpin->setRange(1024, 65535);
    m_portSpin->setValue(8888);
    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setObjectName(QStringLiteral("nameEdit"));
    m_nameEdit->setPlaceholderText(QString::fromUtf8("输入昵称"));

    m_connectBtn = new QPushButton(QString::fromUtf8("连接"), this);
    m_connectBtn->setObjectName(QStringLiteral("connectBtn"));
    m_disconnectBtn = new QPushButton(QString::fromUtf8("断开"), this);
    m_disconnectBtn->setObjectName(QStringLiteral("disconnectBtn"));
    m_disconnectBtn->setEnabled(false);

    QFormLayout *form = new QFormLayout;
    form->addRow(QString::fromUtf8("服务器："), m_hostEdit);
    form->addRow(QString::fromUtf8("端口："), m_portSpin);
    form->addRow(QString::fromUtf8("昵称："), m_nameEdit);
    QVBoxLayout *connLeft = new QVBoxLayout;
    connLeft->addLayout(form);
    QVBoxLayout *connRight = new QVBoxLayout;
    connRight->addWidget(m_connectBtn);
    connRight->addWidget(m_disconnectBtn);
    connRight->addStretch();
    QHBoxLayout *conn = new QHBoxLayout;
    conn->addLayout(connLeft, 3);
    conn->addLayout(connRight, 1);
    QGroupBox *connBox = new QGroupBox(QString::fromUtf8("连接设置"), this);
    connBox->setLayout(conn);

    // ---- 状态 ----
    m_status = new QLabel(QString::fromUtf8("状态：未连接"), this);
    m_status->setObjectName(QStringLiteral("statusLabel"));

    // ---- 消息区 + 在线用户 ----
    m_chatView = new QTextEdit(this);
    m_chatView->setObjectName(QStringLiteral("chatView"));
    m_chatView->setReadOnly(true);
    QFont font(QString::fromUtf8("微软雅黑"));
    font.setPointSize(10);
    m_chatView->setFont(font);

    m_userList = new QListWidget(this);
    m_userList->setObjectName(QStringLiteral("userList"));
    QGroupBox *userBox = new QGroupBox(QString::fromUtf8("在线用户"), this);
    QVBoxLayout *userLayout = new QVBoxLayout(userBox);
    userLayout->addWidget(m_userList);

    QHBoxLayout *mid = new QHBoxLayout;
    mid->addWidget(m_chatView, 3);
    mid->addWidget(userBox, 1);

    // ---- 输入区 ----
    m_targetCombo = new QComboBox(this);
    m_targetCombo->setObjectName(QStringLiteral("targetCombo"));
    m_targetCombo->addItem(QString::fromUtf8("所有人（广播）"), QStringLiteral("all"));

    m_input = new QLineEdit(this);
    m_input->setObjectName(QStringLiteral("inputEdit"));
    m_input->setPlaceholderText(QString::fromUtf8("输入消息，回车发送"));
    m_sendBtn = new QPushButton(QString::fromUtf8("发送"), this);
    m_sendBtn->setObjectName(QStringLiteral("sendBtn"));

    QHBoxLayout *inputRow = new QHBoxLayout;
    inputRow->addWidget(m_targetCombo);
    inputRow->addWidget(m_input, 1);
    inputRow->addWidget(m_sendBtn);

    QVBoxLayout *main = new QVBoxLayout(this);
    main->addWidget(connBox);
    main->addWidget(m_status);
    main->addLayout(mid, 1);
    main->addLayout(inputRow);

    connect(m_connectBtn, &QPushButton::clicked, this, [this]() {
        emit connectRequested(m_hostEdit->text().trimmed(),
                              static_cast<quint16>(m_portSpin->value()),
                              m_nameEdit->text().trimmed());
    });
    connect(m_disconnectBtn, &QPushButton::clicked, this, &ClientWidget::disconnectRequested);
    connect(m_sendBtn, &QPushButton::clicked, this, [this]() {
        const QString content = m_input->text().trimmed();
        if (content.isEmpty())
            return;
        emit chatMessage(m_targetCombo->currentData().toString(), content);
        m_input->clear();
    });
    connect(m_input, &QLineEdit::returnPressed, m_sendBtn, &QPushButton::click);
    connect(m_targetCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int) {
                emit privateTargetChanged(m_targetCombo->currentData().toString());
            });
}

void ClientWidget::appendMessage(const QString &text)
{
    const QString ts = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    m_chatView->append(QStringLiteral("[%1] %2").arg(ts, text));
}

void ClientWidget::setUserList(const QStringList &users)
{
    const QString current = m_targetCombo->currentData().toString();
    m_userList->clear();
    m_userList->addItems(users);

    m_targetCombo->clear();
    m_targetCombo->addItem(QString::fromUtf8("所有人（广播）"), QStringLiteral("all"));
    for (const QString &u : users) {
        if (u == m_selfName)
            continue;
        m_targetCombo->addItem(u, u);
    }
    const int idx = m_targetCombo->findData(current);
    if (idx >= 0)
        m_targetCombo->setCurrentIndex(idx);
}

void ClientWidget::setStatus(const QString &text, bool connected)
{
    m_status->setText(QString::fromUtf8("状态：") + text);
    m_connectBtn->setEnabled(!connected);
    m_disconnectBtn->setEnabled(connected);
    m_hostEdit->setEnabled(!connected);
    m_portSpin->setEnabled(!connected);
    m_nameEdit->setEnabled(!connected);
}

void ClientWidget::setSelfName(const QString &name)
{
    m_selfName = name;
}
