#pragma once

#include <QThread>
#include <QObject>
#include <memory>

/**
 * @brief 工作线程基类（Active Object 模式）
 *
 * 设计意图：
 *  - 每个 WorkerThread 拥有独立的事件循环 (QEventLoop)
 *  - Worker QObject 通过 moveToThread() 移入，所有槽函数在子线程执行
 *  - 子线程与 UI 主线程通过 Qt::QueuedConnection 信号槽通信
 *  - 自动管理生命周期：析构时调用 quit() + wait()
 *
 * 使用范式：
 *   auto* thread = new WorkerThread("Network");
 *   auto* worker = new SomeWorker();
 *   worker->moveToThread(thread);
 *   thread->start();
 *   // Qt::AutoConnection 会自动升级为 QueuedConnection
 *   connect(caller, &Caller::signal, worker, &SomeWorker::slot);
 *
 * 设计模式：Active Object（命令在子线程排队串行执行）
 */
class WorkerThread : public QThread
{
    Q_OBJECT
public:
    explicit WorkerThread(const QString& name = QString(), QObject* parent = nullptr);
    ~WorkerThread() override;

    /// 线程名（便于日志追踪）
    QString threadName() const { return m_name; }

protected:
    void run() override;

private:
    QString m_name;
};
