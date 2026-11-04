#include "DownloadWidget.h"
#include "service/download/DownloadManager.h"
#include "core/theme/ThemeManager.h"
#include "ui/widgets/SCSectionTitle.h"
#include "utils/Logger.hpp"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QProgressBar>
#include <QFileInfo>

DownloadWidget::DownloadWidget(DownloadManager* downloadManager, QWidget* parent, bool showTitle)
    : QWidget(parent)
    , m_downloadManager(downloadManager)
{
    setupUi(showTitle);
    refresh();

    connect(m_downloadManager, &DownloadManager::downloadStarted, this, &DownloadWidget::onDownloadStarted);
    connect(m_downloadManager, &DownloadManager::downloadProgress, this, &DownloadWidget::onDownloadProgress);
    connect(m_downloadManager, &DownloadManager::taskCompleted, this, &DownloadWidget::onDownloadCompleted);
    connect(m_downloadManager, &DownloadManager::taskFailed, this, &DownloadWidget::onDownloadFailed);
    connect(m_downloadManager, &DownloadManager::taskStatusChanged, this, &DownloadWidget::onDownloadStatusChanged);
}

void DownloadWidget::setupUi(bool showTitle)
{
    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    if (showTitle) {
        SCSectionTitle* title = new SCSectionTitle(QString::fromUtf8("下载管理"), false, this);
        root->addWidget(title);
        root->setSpacing(16);
    }

    m_list = new QListWidget(this);
    m_list->setObjectName("downloadList");
    m_list->setSpacing(6);
    root->addWidget(m_list, 1);
}

void DownloadWidget::refresh()
{
    m_list->clear();
    m_itemWidgets.clear();
    m_progressBars.clear();
    m_statusLabels.clear();

    for (DownloadTask* task : m_downloadManager->tasks()) {
        addOrUpdateItem(task);
    }
}

void DownloadWidget::addOrUpdateItem(DownloadTask* task)
{
    if (!task) return;
    QListWidgetItem* item = findItem(task->taskId());
    if (item) {
        // 仅更新已有项
        if (auto* bar = m_progressBars.value(task->taskId())) {
            bar->setMaximum(qMax<qint64>(1, task->totalBytes()));
            bar->setValue(task->receivedBytes());
        }
        if (auto* lbl = m_statusLabels.value(task->taskId())) {
            lbl->setText(statusText(task->status()));
        }
        return;
    }

    QWidget* row = new QWidget;
    QHBoxLayout* layout = new QHBoxLayout(row);
    layout->setContentsMargins(14, 10, 14, 10);
    layout->setSpacing(12);

    QLabel* name = new QLabel(task->fileName());
    name->setObjectName("downloadName");
    layout->addWidget(name, 1);

    QProgressBar* bar = new QProgressBar;
    bar->setObjectName("downloadProgress");
    bar->setMaximumWidth(160);
    bar->setMaximum(qMax<qint64>(1, task->totalBytes()));
    bar->setValue(task->receivedBytes());
    layout->addWidget(bar);
    m_progressBars[task->taskId()] = bar;

    QLabel* status = new QLabel(statusText(task->status()));
    status->setObjectName("downloadStatus");
    status->setFixedWidth(64);
    layout->addWidget(status);
    m_statusLabels[task->taskId()] = status;

    QPushButton* pauseBtn = new QPushButton(QString::fromUtf8("暂停"));
    pauseBtn->setObjectName("downloadActionBtn");
    pauseBtn->setCursor(Qt::PointingHandCursor);
    pauseBtn->setVisible(task->status() == DownloadTask::Status::Downloading);
    connect(pauseBtn, &QPushButton::clicked, this, [this, taskId = task->taskId()]() {
        m_downloadManager->pauseTask(taskId);
    });

    QPushButton* resumeBtn = new QPushButton(QString::fromUtf8("继续"));
    resumeBtn->setObjectName("downloadActionBtn");
    resumeBtn->setCursor(Qt::PointingHandCursor);
    resumeBtn->setVisible(task->status() == DownloadTask::Status::Paused || task->status() == DownloadTask::Status::Failed);
    connect(resumeBtn, &QPushButton::clicked, this, [this, taskId = task->taskId()]() {
        m_downloadManager->resumeTask(taskId);
    });

    QPushButton* cancelBtn = new QPushButton(QString::fromUtf8("取消"));
    cancelBtn->setObjectName("downloadActionBtn");
    cancelBtn->setCursor(Qt::PointingHandCursor);
    connect(cancelBtn, &QPushButton::clicked, this, [this, taskId = task->taskId()]() {
        m_downloadManager->cancelTask(taskId);
    });

    QPushButton* removeBtn = new QPushButton(QString::fromUtf8("删除"));
    removeBtn->setObjectName("downloadActionBtn");
    removeBtn->setCursor(Qt::PointingHandCursor);
    removeBtn->setVisible(task->status() == DownloadTask::Status::Completed ||
                          task->status() == DownloadTask::Status::Cancelled ||
                          task->status() == DownloadTask::Status::Failed);
    connect(removeBtn, &QPushButton::clicked, this, [this, taskId = task->taskId()]() {
        m_downloadManager->removeTask(taskId);
        if (QListWidgetItem* it = findItem(taskId)) {
            int row = m_list->row(it);
            m_list->takeItem(row);
            delete it;
        }
        m_itemWidgets.remove(taskId);
        m_progressBars.remove(taskId);
        m_statusLabels.remove(taskId);
    });

    QWidget* btnGroup = new QWidget;
    QHBoxLayout* btnLayout = new QHBoxLayout(btnGroup);
    btnLayout->setContentsMargins(0, 0, 0, 0);
    btnLayout->setSpacing(6);
    btnLayout->addWidget(pauseBtn);
    btnLayout->addWidget(resumeBtn);
    btnLayout->addWidget(cancelBtn);
    btnLayout->addWidget(removeBtn);
    layout->addWidget(btnGroup);

    item = new QListWidgetItem(m_list);
    item->setSizeHint(QSize(0, 60));
    item->setData(Qt::UserRole, task->taskId());
    m_list->setItemWidget(item, row);
    m_itemWidgets[task->taskId()] = row;
}

QListWidgetItem* DownloadWidget::findItem(const QString& taskId)
{
    for (int i = 0; i < m_list->count(); ++i) {
        QListWidgetItem* it = m_list->item(i);
        if (it->data(Qt::UserRole).toString() == taskId) return it;
    }
    return nullptr;
}

QString DownloadWidget::statusText(DownloadTask::Status s) const
{
    switch (s) {
    case DownloadTask::Status::Pending:     return QString::fromUtf8("等待中");
    case DownloadTask::Status::Downloading: return QString::fromUtf8("下载中");
    case DownloadTask::Status::Paused:      return QString::fromUtf8("已暂停");
    case DownloadTask::Status::Completed:   return QString::fromUtf8("已完成");
    case DownloadTask::Status::Failed:      return QString::fromUtf8("失败");
    case DownloadTask::Status::Cancelled:   return QString::fromUtf8("已取消");
    }
    return QString::fromUtf8("未知");
}

void DownloadWidget::onDownloadStarted(const QString& taskId)
{
    DownloadTask* task = m_downloadManager->task(taskId);
    addOrUpdateItem(task);
}

void DownloadWidget::onDownloadProgress(const QString& taskId, qint64 received, qint64 total)
{
    Q_UNUSED(received)
    Q_UNUSED(total)
    DownloadTask* task = m_downloadManager->task(taskId);
    addOrUpdateItem(task);
}

void DownloadWidget::onDownloadCompleted(const QString& taskId, const QString& filePath)
{
    Q_UNUSED(filePath)
    DownloadTask* task = m_downloadManager->task(taskId);
    addOrUpdateItem(task);
}

void DownloadWidget::onDownloadFailed(const QString& taskId, const QString& error)
{
    Q_UNUSED(error)
    DownloadTask* task = m_downloadManager->task(taskId);
    addOrUpdateItem(task);
}

void DownloadWidget::onDownloadStatusChanged(const QString& taskId, DownloadTask::Status status)
{
    Q_UNUSED(status)
    DownloadTask* task = m_downloadManager->task(taskId);
    addOrUpdateItem(task);
    refresh();  // 按钮可见性随状态变化，需要重绘
}