#ifndef CLIENTWIDGET_H
#define CLIENTWIDGET_H

#include <QWidget>
#include <QLabel>

class QLineEdit;
class QSpinBox;
class QPushButton;
class QListWidget;
class QTextEdit;
class QComboBox;

class ClientWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ClientWidget(QWidget *parent = nullptr);

signals:
    void connectRequested(const QString &host, quint16 port, const QString &name);
    void disconnectRequested();
    void chatMessage(const QString &to, const QString &content);
    void privateTargetChanged(const QString &user);

public slots:
    void appendMessage(const QString &text);
    void setUserList(const QStringList &users);
    void setStatus(const QString &text, bool connected);
    void setSelfName(const QString &name);

private:
    QLineEdit   *m_hostEdit;
    QSpinBox    *m_portSpin;
    QLineEdit   *m_nameEdit;
    QPushButton *m_connectBtn;
    QPushButton *m_disconnectBtn;
    QListWidget *m_userList;
    QTextEdit   *m_chatView;
    QLineEdit   *m_input;
    QPushButton *m_sendBtn;
    QComboBox   *m_targetCombo;
    QLabel      *m_status;
    QString      m_selfName;
};

#endif // CLIENTWIDGET_H
