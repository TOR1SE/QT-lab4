#include "heartbeatthread.h"

#include <QThread>

HeartbeatThread::HeartbeatThread(QObject *parent)
    : QThread(parent), m_alive(true), m_stop(false)
{
}

HeartbeatThread::~HeartbeatThread()
{
    m_stop = true;
    requestInterruption();
    wait(2000);
}

void HeartbeatThread::setAlive(bool alive)
{
    QMutexLocker locker(&m_mutex);
    m_alive = alive;
}

void HeartbeatThread::run()
{
    // 每 3 秒检查一次；连续 3 次（9 秒）没有收到服务器心跳回复则认为掉线
    int missed = 0;
    while (!m_stop && !isInterruptionRequested()) {
        msleep(3000);
        if (m_stop || isInterruptionRequested())
            break;

        bool alive;
        {
            QMutexLocker locker(&m_mutex);
            alive = m_alive;
            m_alive = false; // 置为未确认，等待主线程收到 pong 后重新 setAlive(true)
        }

        if (alive) {
            missed = 0;
        } else {
            ++missed;
            if (missed >= 3) {
                emit timeoutDetected();
                missed = 0;
            }
        }
    }
}
