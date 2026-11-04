#include "DownloadTask.h"
#include "utils/Logger.hpp"

#include <QFileInfo>
#include <QDir>
#include <QNetworkRequest>

DownloadTask::DownloadTask(const QString& taskId,
                           qint64 musicId,
                           const QString& url,
                           const QString& filePath,
                           const QString& fileName,
                           qint64 receivedBytes,
                           qint64 totalBytes,
                           QObject* parent)
    : QObject(parent)
    , m_taskId(taskId)
    , m_musicId(musicId)
    , m_url(url)
    , m_filePath(filePath)
    , m_fileName(fileName)
    , m_receivedBytes(receivedBytes)
    , m_totalBytes(totalBytes)
    , m_status(Status::Pending)
{
    // 每个任务独立的 NAM，便于多任务并发控制
    m_nam = new QNetworkAccessManager(this);
    setStatus(Status::Pending);
}

DownloadTask::~DownloadTask()
{
    closeFile();
    if (m_reply) {
        m_reply->abort();
        m_reply->deleteLater();
    }
}

QJsonObject DownloadTask::toJson() const
{
    QJsonObject obj;
    obj["taskId"] = m_taskId;
    obj["musicId"] = m_musicId;
    obj["url"] = m_url;
    obj["filePath"] = m_filePath;
    obj["fileName"] = m_fileName;
    obj["receivedBytes"] = m_receivedBytes;
    obj["totalBytes"] = m_totalBytes;
    obj["status"] = static_cast<int>(m_status);
    obj["errorString"] = m_errorString;
    return obj;
}

void DownloadTask::start()
{
    if (m_status == Status::Downloading || m_status == Status::Completed || m_status == Status::Cancelled)
        return;

    // 确保目录存在
    QFileInfo info(m_filePath);
    QDir dir = info.dir();
    if (!dir.exists()) dir.mkpath(".");

    // 断点续传：文件已存在则追加，否则新建
    bool append = (m_receivedBytes > 0 && QFile::exists(m_filePath));
    m_file = new QFile(m_filePath, this);
    QIODevice::OpenMode mode = append ? QIODevice::Append : QIODevice::WriteOnly;
    if (!m_file->open(mode)) {
        setStatus(Status::Failed);
        m_errorString = QString::fromUtf8("无法打开文件: %1").arg(m_file->errorString());
        emit failed(m_errorString);
        return;
    }

    QNetworkRequest req(m_url);
    if (m_receivedBytes > 0) {
        req.setRawHeader("Range", QString("bytes=%1-").arg(m_receivedBytes).toUtf8());
    }

    m_reply = m_nam->get(req);
    connect(m_reply, &QNetworkReply::readyRead, this, &DownloadTask::onReadyRead);
    connect(m_reply, &QNetworkReply::finished, this, &DownloadTask::onFinished);
    // Qt6: error 信号更名为 errorOccurred，直接取地址即可
    connect(m_reply, &QNetworkReply::errorOccurred,
            this, &DownloadTask::onError);
    connect(m_reply, &QNetworkReply::downloadProgress,
            this, &DownloadTask::onDownloadProgress);

    setStatus(Status::Downloading);
}

void DownloadTask::pause()
{
    if (m_status != Status::Downloading || !m_reply) return;
    m_reply->abort();
    setStatus(Status::Paused);
}

void DownloadTask::resume()
{
    if (m_status != Status::Paused && m_status != Status::Failed) return;
    start();
}

void DownloadTask::cancel()
{
    if (m_reply) {
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
    closeFile();
    if (QFile::exists(m_filePath)) QFile::remove(m_filePath);
    m_receivedBytes = 0;
    m_totalBytes = 0;
    setStatus(Status::Cancelled);
}

void DownloadTask::onReadyRead()
{
    if (!m_file || !m_reply) return;
    QByteArray data = m_reply->readAll();
    qint64 written = m_file->write(data);
    if (written < 0) {
        m_reply->abort();
        setStatus(Status::Failed);
        m_errorString = QString::fromUtf8("文件写入失败: %1").arg(m_file->errorString());
        emit failed(m_errorString);
        return;
    }
    m_receivedBytes += written;
}

void DownloadTask::onFinished()
{
    if (!m_reply) return;

    int statusCode = m_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    bool ok = (statusCode == 200 || statusCode == 206);

    if (m_cancelled || m_status == Status::Cancelled) {
        // 已在 cancel() 中处理
    } else if (!ok && m_status != Status::Failed) {
        setStatus(Status::Failed);
        m_errorString = QString::fromUtf8("HTTP %1").arg(statusCode);
        emit failed(m_errorString);
    } else if (m_status != Status::Failed && m_status != Status::Paused) {
        closeFile();
        setStatus(Status::Completed);
        emit completed(m_filePath);
    }

    m_reply->deleteLater();
    m_reply = nullptr;
}

void DownloadTask::onError(QNetworkReply::NetworkError code)
{
    if (!m_reply || code == QNetworkReply::NoError) return;
    // abort 导致的错误通常是 pause/cancel，不视为失败
    if (m_status == Status::Paused || m_status == Status::Cancelled) return;

    setStatus(Status::Failed);
    m_errorString = m_reply->errorString();
    emit failed(m_errorString);
}

void DownloadTask::onDownloadProgress(qint64 received, qint64 total)
{
    // Range 请求时 total 是剩余字节数，需加上已下载字节
    if (m_receivedBytes > 0 && total > 0) {
        total += m_receivedBytes;
    }
    if (total > 0) m_totalBytes = total;
    emit progress(m_receivedBytes, m_totalBytes);
}

void DownloadTask::setStatus(Status s)
{
    if (m_status == s) return;
    m_status = s;
    emit statusChanged(s);
}

void DownloadTask::closeFile()
{
    if (m_file) {
        m_file->close();
        m_file->deleteLater();
        m_file = nullptr;
    }
}
