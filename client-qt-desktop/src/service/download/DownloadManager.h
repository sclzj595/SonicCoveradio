#pragma once

#include "DownloadTask.h"

#include <QObject>
#include <QHash>
#include <QRecursiveMutex>
#include <QSqlDatabase>
#include <QJsonArray>

class DownloadManager : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(DownloadManager)

public:
    explicit DownloadManager(QObject* parent = nullptr);
    ~DownloadManager() override;

    QString addTask(qint64 musicId, const QString& url, const QString& fileName);

    void pauseTask(const QString& taskId);
    void resumeTask(const QString& taskId);
    void cancelTask(const QString& taskId);
    void removeTask(const QString& taskId);

    void start();

    QList<DownloadTask*> tasks() const;
    DownloadTask* task(const QString& taskId) const;

    QJsonArray exportTasks() const;

    QString downloadDir() const;
    void setDownloadDir(const QString& dir);
    int maxConcurrent() const;
    void setMaxConcurrent(int n);

signals:
    void downloadStarted(const QString& taskId);
    void downloadProgress(const QString& taskId, qint64 received, qint64 total);
    void taskStatusChanged(const QString& taskId, DownloadTask::Status status);
    void taskCompleted(const QString& taskId, const QString& filePath);
    void taskFailed(const QString& taskId, const QString& error);

private slots:
    void onTaskProgress(qint64 received, qint64 total);
    void onTaskCompleted(const QString& filePath);
    void onTaskFailed(const QString& error);
    void onTaskStatusChanged(DownloadTask::Status status);

private:
    void processQueue();
    void saveTask(const DownloadTask* task);
    void deleteTask(const QString& taskId);
    void loadTasks();
    QString generateTaskId(qint64 musicId);
    QString defaultDownloadDir() const;

    QHash<QString, DownloadTask*> m_tasks;
    mutable QRecursiveMutex m_mutex;
    int m_maxConcurrent = 3;
    QString m_downloadDir;

    QSqlDatabase m_db;
    bool m_dbOpened = false;
};
