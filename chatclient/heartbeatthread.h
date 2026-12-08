#ifndef HEARTBEATTHREAD_H
#define HEARTBEATTHREAD_H

#include <QThread>
#include <QMutex>

// 第二种多线程实现方式：继承 QThread 并重写 run()。
// 周期性检测连接是否仍然存活；连续多次超时则发信号通知主线程。
// 注意：线程类本身（this） living 在主线程，只有 run() 里的代码在新线程执行。
class HeartbeatThread : public QThread
{
    Q_OBJECT
public:
    explicit HeartbeatThread(QObject *parent = nullptr);
    ~HeartbeatThread() override;

    void setAlive(bool alive);

signals:
    void timeoutDetected();

protected:
    void run() override;

private:
    mutable QMutex m_mutex;
    bool m_alive;
    volatile bool m_stop;
};

#endif // HEARTBEATTHREAD_H
