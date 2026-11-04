#pragma once

#include <QObject>
#include <QString>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrl>
#include <QJsonObject>

/**
 * @brief 单个下载任务
 *
 * 职责：管理一个 URL 到本地文件的下载生命周期。
 * 每个任务拥有独立的 QNetworkAccessManager，支持多任务并发。
 * 支持断点续传（Range 请求头）。
 */
class DownloadTask : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(DownloadTask)

public:
    enum class Status {
        Pending,
        Downloading,
        Paused,
        Completed,
        Failed,
        Cancelled
    };
    Q_ENUM(Status)

    explicit DownloadTask(const QString& taskId,
                          qint64 musicId,
                          const QString& url,
                          const QString& filePath,
                          const QString& fileName,
                          qint64 receivedBytes = 0,
                          qint64 totalBytes = 0,
                          QObject* parent = nullptr);
    ~DownloadTask();

    QString taskId() const { return m_taskId; }
    qint64 musicId() const { return m_musicId; }
    QString url() const { return m_url; }
    QString filePath() const { return m_filePath; }
    QString fileName() const { return m_fileName; }
    qint64 receivedBytes() const { return m_receivedBytes; }
    qint64 totalBytes() const { return m_totalBytes; }
    Status status() const { return m_status; }
    QString errorString() const { return m_errorString; }

    QJsonObject toJson() const;

public slots:
    void start();
    void pause();
    void resume();
    void cancel();

signals:
    void progress(qint64 received, qint64 total);
    void completed(const QString& filePath);
    void failed(const QString& error);
    void statusChanged(DownloadTask::Status status);

private slots:
    void onReadyRead();
    void onFinished();
    void onError(QNetworkReply::NetworkError code);
    void onDownloadProgress(qint64 received, qint64 total);

private:
    void setStatus(Status s);
    void closeFile();

    QString m_taskId;
    qint64 m_musicId = 0;
    QString m_url;
    QString m_filePath;
    QString m_fileName;
    qint64 m_receivedBytes = 0;
    qint64 m_totalBytes = 0;
    Status m_status = Status::Pending;
    QString m_errorString;

    QNetworkAccessManager* m_nam = nullptr;
    QNetworkReply* m_reply = nullptr;
    QFile* m_file = nullptr;
    bool m_cancelled = false;
};