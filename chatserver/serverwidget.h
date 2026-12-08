#ifndef SERVERWIDGET_H
#define SERVERWIDGET_H

#include <QWidget>
#include <QLabel>

class QSpinBox;
class QPushButton;
class QListWidget;
class QTextEdit;

class ServerWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ServerWidget(QWidget *parent = nullptr);

signals:
    void startRequested(quint16 port);
    void stopRequested();

public slots:
    void appendLog(const QString &text);
    void setUserList(const QStringList &users);
    void setStatus(bool running, int clientCount);

private:
    QSpinBox   *m_portSpin;
    QPushButton *m_startBtn;
    QPushButton *m_stopBtn;
    QListWidget *m_userList;
    QTextEdit   *m_log;
    QLabel      *m_status;
};

#endif // SERVERWIDGET_H
