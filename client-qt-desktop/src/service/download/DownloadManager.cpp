#include "DownloadManager.h"
#include "utils/Logger.hpp"

#include <QStandardPaths>
#include <QDir>
#include <QUuid>
#include <QDateTime>
#include <QSqlQuery>
#include <QSqlError>
#include <QJsonObject>

DownloadManager::DownloadManager(QObject* parent)
    : QObject(parent)
{
    // ★ P0: 初始化 m_downloadDir 为默认路径（供设置面板修改）
    m_downloadDir = defaultDownloadDir();

    // 使用独立连接名，避免跨线程问题
    QString connName = QString("download_mgr_%1").arg(reinterpret_cast<quintptr>(this));
    m_db = QSqlDatabase::addDatabase("QSQLITE", connName);
    QString dbPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir(dbPath).mkpath(".");
    m_db.setDatabaseName(dbPath + "/downloads.db");
    m_dbOpened = m_db.open();
    if (!m_dbOpened) {
        LOG_WARN("[DownloadManager] failed to open db:" << m_db.lastError().text());
        return;
    }

    QSqlQuery q(m_db);
    // ★ P0: DDL 错误检查
    if (!q.exec("CREATE TABLE IF NOT EXISTS download_task ("
           "task_id TEXT PRIMARY KEY,"
           "music_id INTEGER,"
           "url TEXT NOT NULL,"
           "file_path TEXT NOT NULL,"
           "file_name TEXT NOT NULL,"
           "received_bytes INTEGER DEFAULT 0,"
           "total_bytes INTEGER DEFAULT 0,"
           "status INTEGER DEFAULT 0,"
           "error_string TEXT,"
           "created_at INTEGER DEFAULT 0"
           ")")) {
        LOG_WARN("[DownloadManager] CREATE TABLE failed:" << q.lastError().text());
    }
}

DownloadManager::~DownloadManager()
{
    QMutexLocker lock(&m_mutex);
    for (auto it = m_tasks.begin(); it != m_tasks.end(); ++it) {
        it.value()->cancel();
        it.value()->deleteLater();
    }
    m_tasks.clear();
    if (m_dbOpened) m_db.close();
}

void DownloadManager::start()
{
    loadTasks();
    processQueue();
}

QString DownloadManager::addTask(qint64 musicId, const QString& url, const QString& fileName)
{
    if (url.isEmpty() || fileName.isEmpty()) return {};

    QString taskId = generateTaskId(musicId);
    // ★ P0: 优先使用 m_downloadDir（可由设置面板修改）
    QString baseDir = m_downloadDir.isEmpty() ? defaultDownloadDir() : m_downloadDir;
    QDir().mkpath(baseDir);
    QString filePath = baseDir + "/" + fileName;

    QMutexLocker lock(&m_mutex);
    if (m_tasks.contains(taskId)) {
        LOG_INFO("[DownloadManager] task already exists:" << taskId);
        return taskId;
    }

    auto* task = new DownloadTask(taskId, musicId, url, filePath, fileName, 0, 0, this);
    connect(task, &DownloadTask::progress, this, &DownloadManager::onTaskProgress);
    connect(task, &DownloadTask::completed, this, &DownloadManager::onTaskCompleted);
    connect(task, &DownloadTask::failed, this, &DownloadManager::onTaskFailed);
    connect(task, &DownloadTask::statusChanged, this, &DownloadManager::onTaskStatusChanged);

    m_tasks[taskId] = task;
    saveTask(task);
    emit downloadStarted(taskId);
    processQueue();
    return taskId;
}

void DownloadManager::pauseTask(const QString& taskId)
{
    QMutexLocker lock(&m_mutex);
    if (auto* t = m_tasks.value(taskId)) t->pause();
}

void DownloadManager::resumeTask(const QString& taskId)
{
    QMutexLocker lock(&m_mutex);
    if (auto* t = m_tasks.value(taskId)) {
        t->resume();
        processQueue();
    }
}

void DownloadManager::cancelTask(const QString& taskId)
{
    QMutexLocker lock(&m_mutex);
    if (auto* t = m_tasks.value(taskId)) t->cancel();
}

void DownloadManager::removeTask(const QString& taskId)
{
    QMutexLocker lock(&m_mutex);
    auto* t = m_tasks.take(taskId);
    if (t) {
        t->cancel();
        t->deleteLater();
    }
    deleteTask(taskId);
}

QList<DownloadTask*> DownloadManager::tasks() const
{
    QMutexLocker lock(&m_mutex);
    return m_tasks.values();
}

DownloadTask* DownloadManager::task(const QString& taskId) const
{
    QMutexLocker lock(&m_mutex);
    return m_tasks.value(taskId);
}

QJsonArray DownloadManager::exportTasks() const
{
    QJsonArray arr;
    QMutexLocker lock(&m_mutex);
    for (auto it = m_tasks.begin(); it != m_tasks.end(); ++it)
        arr.append(it.value()->toJson());
    return arr;
}

// ★ P0: 全局下载设置 getter/setter
QString DownloadManager::downloadDir() const
{
    return m_downloadDir.isEmpty() ? defaultDownloadDir() : m_downloadDir;
}

void DownloadManager::setDownloadDir(const QString& dir)
{
    if (dir.isEmpty() || m_downloadDir == dir) return;
    QString normalized = QDir::toNativeSeparators(dir);
    QDir().mkpath(normalized);
    {
        QMutexLocker lock(&m_mutex);
        m_downloadDir = normalized;
    }
    LOG_INFO("[DownloadManager] downloadDir updated to:" << normalized);
}

int DownloadManager::maxConcurrent() const
{
    return m_maxConcurrent;
}

void DownloadManager::setMaxConcurrent(int n)
{
    if (n < 1) n = 1;
    if (n > 16) n = 16;  // ★ 硬上限保护
    {
        QMutexLocker lock(&m_mutex);
        if (m_maxConcurrent == n) return;
        m_maxConcurrent = n;
    }
    LOG_INFO("[DownloadManager] maxConcurrent updated to:" << n);
    processQueue();  // 立即重排
}

void DownloadManager::processQueue()
{
    QMutexLocker lock(&m_mutex);

    // 统计当前下载中任务数
    int running = 0;
    for (auto it = m_tasks.begin(); it != m_tasks.end(); ++it) {
        if (it.value()->status() == DownloadTask::Status::Downloading) ++running;
    }
    if (running >= m_maxConcurrent) return;

    // FIFO：按创建时间/入库顺序启动等待中任务
    // 简化：按 QHash 遍历顺序，实际可改为按 created_at 排序
    for (auto it = m_tasks.begin(); it != m_tasks.end() && running < m_maxConcurrent; ++it) {
        auto* t = it.value();
        if (t->status() == DownloadTask::Status::Pending || t->status() == DownloadTask::Status::Paused) {
            t->start();
            ++running;
        }
    }
}

void DownloadManager::saveTask(const DownloadTask* task)
{
    if (!m_dbOpened || !task) return;
    QSqlQuery q(m_db);
    q.prepare("INSERT OR REPLACE INTO download_task ("
              "task_id, music_id, url, file_path, file_name, received_bytes, total_bytes, status, error_string, created_at)"
              "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(task->taskId());
    q.addBindValue(task->musicId());
    q.addBindValue(task->url());
    q.addBindValue(task->filePath());
    q.addBindValue(task->fileName());
    q.addBindValue(task->receivedBytes());
    q.addBindValue(task->totalBytes());
    q.addBindValue(static_cast<int>(task->status()));
    q.addBindValue(task->errorString());
    q.addBindValue(QDateTime::currentDateTimeUtc().toSecsSinceEpoch());
    if (!q.exec()) {
        LOG_WARN("[DownloadManager] saveTask failed:" << q.lastError().text());
    }
}

void DownloadManager::deleteTask(const QString& taskId)
{
    if (!m_dbOpened) return;
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM download_task WHERE task_id = ?");
    q.addBindValue(taskId);
    q.exec();
}

void DownloadManager::loadTasks()
{
    if (!m_dbOpened) return;
    QSqlQuery q(m_db);
    q.prepare("SELECT * FROM download_task WHERE status NOT IN (?, ?) ORDER BY created_at ASC");
    q.addBindValue(static_cast<int>(DownloadTask::Status::Completed));
    q.addBindValue(static_cast<int>(DownloadTask::Status::Cancelled));
    if (!q.exec()) return;

    while (q.next()) {
        QString taskId = q.value("task_id").toString();
        if (m_tasks.contains(taskId)) continue;

        qint64 musicId = q.value("music_id").toLongLong();
        QString url = q.value("url").toString();
        QString filePath = q.value("file_path").toString();
        QString fileName = q.value("file_name").toString();
        qint64 received = q.value("received_bytes").toLongLong();
        qint64 total = q.value("total_bytes").toLongLong();
        auto status = static_cast<DownloadTask::Status>(q.value("status").toInt());
        QString error = q.value("error_string").toString();

        // 数据库里只有 Pending/Paused/Failed 需要恢复；统一恢复为 Pending 重新调度
        if (status == DownloadTask::Status::Downloading) status = DownloadTask::Status::Pending;

        auto* task = new DownloadTask(taskId, musicId, url, filePath, fileName, received, total, this);
        // 直接设置内部状态，不触发信号风暴
        task->setProperty("restoredStatus", static_cast<int>(status));
        connect(task, &DownloadTask::progress, this, &DownloadManager::onTaskProgress);
        connect(task, &DownloadTask::completed, this, &DownloadManager::onTaskCompleted);
        connect(task, &DownloadTask::failed, this, &DownloadManager::onTaskFailed);
        connect(task, &DownloadTask::statusChanged, this, &DownloadManager::onTaskStatusChanged);
        m_tasks[taskId] = task;
    }
}

QString DownloadManager::generateTaskId(qint64 musicId)
{
    return QString("dl_%1_%2").arg(musicId).arg(QDateTime::currentDateTimeUtc().toMSecsSinceEpoch());
}

QString DownloadManager::defaultDownloadDir() const
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::MusicLocation)
                   + "/SonicCoveradio/Downloads";
    QDir(path).mkpath(".");
    return path;
}

void DownloadManager::onTaskProgress(qint64 received, qint64 total)
{
    auto* task = qobject_cast<DownloadTask*>(sender());
    if (!task) return;
    saveTask(task);
    emit downloadProgress(task->taskId(), received, total);
}

void DownloadManager::onTaskCompleted(const QString& filePath)
{
    auto* task = qobject_cast<DownloadTask*>(sender());
    if (!task) return;
    saveTask(task);
    emit taskCompleted(task->taskId(), filePath);
    processQueue();
}

void DownloadManager::onTaskFailed(const QString& error)
{
    auto* task = qobject_cast<DownloadTask*>(sender());
    if (!task) return;
    saveTask(task);
    emit taskFailed(task->taskId(), error);
    processQueue();
}

void DownloadManager::onTaskStatusChanged(DownloadTask::Status status)
{
    auto* task = qobject_cast<DownloadTask*>(sender());
    if (!task) return;
    saveTask(task);
    emit taskStatusChanged(task->taskId(), status);
    if (status == DownloadTask::Status::Completed || status == DownloadTask::Status::Failed || status == DownloadTask::Status::Cancelled)
        processQueue();
}
