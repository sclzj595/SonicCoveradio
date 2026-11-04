#include "WorkerThread.h"
#include "utils/Logger.hpp"

WorkerThread::WorkerThread(const QString& name, QObject* parent)
    : QThread(parent)
    , m_name(name.isEmpty() ? QStringLiteral("Worker-%1").arg(reinterpret_cast<quintptr>(this)) : name)
{
    // 确保线程退出时 QThread 对象自动删除（若没有 parent），避免手动管理
    setObjectName(m_name);
}

WorkerThread::~WorkerThread()
{
    quit();
    if (!wait(5000)) {
        LOG_WARN("[WorkerThread]" << m_name << "timeout on quit(), force terminating");
        terminate();
        wait(3000);
    }
}

void WorkerThread::run()
{
    LOG_INFO("[WorkerThread]" << m_name << "started, threadId=" << QThread::currentThreadId());
    exec();  // 进入事件循环
    LOG_INFO("[WorkerThread]" << m_name << "stopped");
}
