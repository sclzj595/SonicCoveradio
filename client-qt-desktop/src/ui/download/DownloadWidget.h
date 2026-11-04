#pragma once

#include <QWidget>
#include <QListWidget>
#include <QPushButton>
#include <QLabel>
#include <QProgressBar>
#include <QHash>
#include "service/download/DownloadTask.h"

class DownloadManager;

/**
 * @brief 下载管理页面
 *
 * 职责：展示所有下载任务，支持暂停/继续/取消/删除。
 */
class DownloadWidget : public QWidget
{
    Q_OBJECT

public:
    explicit DownloadWidget(DownloadManager* downloadManager, QWidget* parent = nullptr, bool showTitle = true);

public slots:
    void refresh();

private slots:
    void onDownloadStarted(const QString& taskId);
    void onDownloadProgress(const QString& taskId, qint64 received, qint64 total);
    void onDownloadCompleted(const QString& taskId, const QString& filePath);
    void onDownloadFailed(const QString& taskId, const QString& error);
    void onDownloadStatusChanged(const QString& taskId, DownloadTask::Status status);

private:
    void setupUi(bool showTitle);
    void addOrUpdateItem(DownloadTask* task);
    QListWidgetItem* findItem(const QString& taskId);
    QString statusText(DownloadTask::Status s) const;

    DownloadManager* m_downloadManager;
    QListWidget* m_list;
    QHash<QString, QWidget*> m_itemWidgets;
    QHash<QString, QProgressBar*> m_progressBars;
    QHash<QString, QLabel*> m_statusLabels;
};