import codecs

content = r'''
#include "ImageLoader.h"
#include "utils/Logger.hpp"
#include "core/network/NetworkService.h"
#include "core/network/NetworkTypes.h"

#include <QImage>
#include <QUrl>
#include <QThread>
#include <QElapsedTimer>
#include <QCryptographicHash>
#include <QStandardPaths>
#include <QPixmapCache>
#include <QDir>
#include <QFileInfo>
#include <QTimer>
#include <QtConcurrent>

static QImage parseImageData(const QByteArray& data)
{
    QImage result;
    if (!data.isEmpty() && result.loadFromData(data)) {
        if (result.format() != QImage::Format_ARGB32 &&
            result.format() != QImage::Format_ARGB32_Premultiplied) {
            result = result.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        }
    }
    return result;
}

static qint64 imageByteSize(const QImage& img)
{
    if (img.isNull()) return 0;
    return img.width() * img.height() * 4;
}

ImageLoader::ImageLoader(NetworkService* net, QObject* parent)
    : QObject(parent)
    , m_net(net)
{
    m_downloadCache.setMaxCost(32 * 1024 * 1024);
    m_scaledCache.setMaxCost(16 * 1024 * 1024);
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/cache/covers");
    connect(m_net, &NetworkService::responseReceived,
            this, &ImageLoader::onNetResponse);

    m_trimTimer = new QTimer(this);
    m_trimTimer->setInterval(60 * 60 * 1000);
    connect(m_trimTimer, &QTimer::timeout, this, &ImageLoader::onTrimTimer);
    m_trimTimer->start();
    LOG_INFO("[ImageLoader]" << "initialized, downloadCache=32MB, scaledCache=16MB, disk trim=1h");
}

QPixmap ImageLoader::placeholderPixmap(int size)
{
    QPixmap pix(size, size);
    pix.fill(QColor(40, 30, 50));
    return pix;
}

QString ImageLoader::normalizeUrl(const QString& url) const
{
    QString result = url.trimmed();
    if (result.startsWith("http://") && result.contains("music.126.net")) {
        result.replace(0, 7, "https://");
    }
    return result;
}

QString ImageLoader::downloadCacheKey(const QString& url) const
{
    return url;
}

QString ImageLoader::scaledCacheKey(const QString& url, const QSize& size) const
{
    return QString("%1_%2x%3").arg(url).arg(size.width()).arg(size.height());
}

void ImageLoader::loadCover(const QString& url, ImageCallback callback, QSize wantedSize)
{
    if (url.isEmpty()) {
        if (callback) callback(placeholderPixmap(wantedSize.width()));
        return;
    }

    QString normalizedUrl = normalizeUrl(url);
    QString scaledKey = scaledCacheKey(normalizedUrl, wantedSize);
    QString downloadKey = downloadCacheKey(normalizedUrl);

    {
        QMutexLocker lock(&m_mutex);
        if (auto* cachedScaled = m_scaledCache.object(scaledKey)) {
            m_scaledCacheHits++;
            QImage scaled = *cachedScaled;
            LOG_DEBUG("[ImageLoader]" << "scaled cache hit, key=" << scaledKey);
            if (callback) {
                QMetaObject::invokeMethod(this, [cb = std::move(callback), scaled]() {
                    QPixmap pix = QPixmap::fromImage(scaled);
                    cb(pix);
                }, Qt::QueuedConnection);
            }
            return;
        }

        if (auto* cachedOriginal = m_downloadCache.object(downloadKey)) {
            m_downloadCacheHits++;
            QImage original = *cachedOriginal;
            LOG_DEBUG("[ImageLoader]" << "download cache hit, key=" << downloadKey);
            PendingRequest pr;
            pr.url = normalizedUrl;
            pr.wantedSize = wantedSize;
            if (callback) pr.callbacks.append(std::move(callback));
            m_pendingRequests[downloadKey].append(pr);
            lock.unlock();
            scaleInBackground(normalizedUrl, original, wantedSize);
            return;
        }

        m_cacheMisses++;

        if (m_downloadingUrls.contains(downloadKey)) {
            PendingRequest pr;
            pr.url = normalizedUrl;
            pr.wantedSize = wantedSize;
            if (callback) pr.callbacks.append(std::move(callback));
            m_pendingRequests[downloadKey].append(pr);
            LOG_DEBUG("[ImageLoader]" << "already downloading, merged callback, url=" << downloadKey);
            return;
        }

        if (m_queuedUrls.contains(downloadKey)) {
            PendingRequest pr;
            pr.url = normalizedUrl;
            pr.wantedSize = wantedSize;
            if (callback) pr.callbacks.append(std::move(callback));
            m_pendingRequests[downloadKey].append(pr);
            LOG_DEBUG("[ImageLoader]" << "already queued, merged callback, url=" << downloadKey);
            return;
        }

        if (m_inflightCount.load() >= m_maxInflight) {
            if (m_requestQueue.size() >= m_maxQueueSize) {
                LOG_WARN("[ImageLoader]" << "queue full, dropping request, url=" << downloadKey);
                if (callback) callback(placeholderPixmap(wantedSize.width()));
                return;
            }
            m_queuedUrls.insert(downloadKey);
            m_requestQueue.append({normalizedUrl, wantedSize});
            PendingRequest pr;
            pr.url = normalizedUrl;
            pr.wantedSize = wantedSize;
            if (callback) pr.callbacks.append(std::move(callback));
            m_pendingRequests[downloadKey].append(pr);
            LOG_DEBUG("[ImageLoader]" << "buffered (queue size=" << m_requestQueue.size()
                      << "), url=" << downloadKey);
            return;
        }

        m_downloadingUrls.insert(downloadKey);
        PendingRequest pr;
        pr.url = normalizedUrl;
        pr.wantedSize = wantedSize;
        if (callback) pr.callbacks.append(std::move(callback));
        m_pendingRequests[downloadKey].append(pr);
        m_inflightCount.fetch_add(1);

        QElapsedTimer reqTimer;
        reqTimer.start();
        m_requestTimers.insert(downloadKey, reqTimer);
    }

    QPointer<ImageLoader> self(this);
    (void)QtConcurrent::run([self, normalizedUrl, downloadKey, wantedSize]() {
        if (!self) return;
        QImage diskImg = self->loadFromDisk(downloadKey);
        if (!diskImg.isNull()) {
            QMetaObject::invokeMethod(self, [self, normalizedUrl, diskImg]() {
                if (!self) return;
                self->finishDownload(normalizedUrl, diskImg);
            }, Qt::QueuedConnection);
            return;
        }

        QMetaObject::invokeMethod(self, [self, normalizedUrl, downloadKey, wantedSize]() {
            if (!self) return;
            LOG_DEBUG("[ImageLoader]" << "start download, url=" << downloadKey
                      << "inflight=" << self->m_inflightCount.load() << "/" << self->m_maxInflight);

            quint64 reqId = self->m_nextReqId++;
            NetRequest req;
            req.requestId = reqId;
            req.method = NetMethod::GET;
            req.path = normalizedUrl;
            req.timeoutMs = 10000;
            req.tag = "image";

            QMutexLocker lock(&self->m_mutex);
            self->m_requestMetaMap[reqId] = {normalizedUrl, wantedSize, "image"};
            lock.unlock();

            self->m_net->send(req);
        }, Qt::QueuedConnection);
    });
}

void ImageLoader::loadCover(const QString& url, ImageCallback callback, int size)
{
    loadCover(url, std::move(callback), QSize(size, size));
}

void ImageLoader::preload(const QString& url, QSize wantedSize)
{
    if (url.isEmpty()) return;
    loadCover(url, ImageCallback(), wantedSize);
}

void ImageLoader::drainQueue()
{
    while (true) {
        QueuedUrl qurl;

        {
            QMutexLocker lock(&m_mutex);
            if (m_inflightCount.load() >= m_maxInflight) return;
            if (m_requestQueue.isEmpty()) return;

            qurl = m_requestQueue.takeFirst();
            QString downloadKey = downloadCacheKey(qurl.url);
            m_queuedUrls.remove(downloadKey);

            if (auto* cached = m_downloadCache.object(downloadKey)) {
                QImage original = *cached;
                lock.unlock();
                scaleInBackground(qurl.url, original, qurl.wantedSize);
                continue;
            }

            if (m_downloadingUrls.contains(downloadKey)) {
                continue;
            }

            m_downloadingUrls.insert(downloadKey);
            m_inflightCount.fetch_add(1);

            QElapsedTimer reqTimer;
            reqTimer.start();
            m_requestTimers.insert(downloadKey, reqTimer);
        }

        QPointer<ImageLoader> self(this);
        (void)QtConcurrent::run([self, qurl]() {
            if (!self) return;
            QString downloadKey = self->downloadCacheKey(qurl.url);
            QImage diskImg = self->loadFromDisk(downloadKey);
            if (!diskImg.isNull()) {
                QMetaObject::invokeMethod(self, [self, url = qurl.url, diskImg]() {
                    if (!self) return;
                    self->finishDownload(url, diskImg);
                }, Qt::QueuedConnection);
                return;
            }

            QMetaObject::invokeMethod(self, [self, qurl]() {
                if (!self) return;
                LOG_DEBUG("[ImageLoader]" << "drainQueue start download, url=" << qurl.url
                          << "remaining=" << self->m_requestQueue.size());

                quint64 reqId = self->m_nextReqId++;
                NetRequest req;
                req.requestId = reqId;
                req.method = NetMethod::GET;
                req.path = qurl.url;
                req.timeoutMs = 10000;
                req.tag = "image";

                QMutexLocker lock(&m_mutex);
                self->m_requestMetaMap[reqId] = {qurl.url, qurl.wantedSize, "image"};
                lock.unlock();

                self->m_net->send(req);
            }, Qt::QueuedConnection);
        });

        return;
    }
}

QString ImageLoader::diskCacheFilePath(const QString& key) const
{
    QString hash = QCryptographicHash::hash(key.toUtf8(), QCryptographicHash::Md5).toHex();
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
           + "/cache/covers/" + hash + ".png";
}

QImage ImageLoader::loadFromDisk(const QString& key) const
{
    QString path = diskCacheFilePath(key);
    QImage img;
    if (QFile::exists(path) && img.load(path)) {
        return img;
    }
    return QImage();
}

void ImageLoader::saveToDisk(const QString& key, const QImage& img) const
{
    if (img.isNull()) return;
    QString path = diskCacheFilePath(key);
    QDir().mkpath(QFileInfo(path).path());
    if (!img.save(path, "PNG")) {
        LOG_WARN("[ImageLoader]" << "saveToDisk failed, path=" << path);
    }
}

void ImageLoader::trimDiskCache(int maxFiles) const
{
    QString dirPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/cache/covers";
    QDir dir(dirPath);
    QFileInfoList list = dir.entryInfoList(QStringList() << "*.png", QDir::Files, QDir::Time);
    if (list.size() <= maxFiles) return;
    int removed = 0;
    for (int i = maxFiles; i < list.size(); ++i) {
        if (QFile::remove(list[i].absoluteFilePath())) removed++;
    }
    LOG_INFO("[ImageLoader]" << "disk cache trimmed, removed=" << removed
              << "remaining=" << maxFiles);
}

void ImageLoader::onTrimTimer()
{
    (void)QtConcurrent::run([this]() {
        trimDiskCache(500);
    });
}

void ImageLoader::clearCache()
{
    QMutexLocker lock(&m_mutex);
    m_downloadCache.clear();
    m_scaledCache.clear();
    m_downloadingUrls.clear();
    m_pendingRequests.clear();
    m_requestTimers.clear();
    m_requestQueue.clear();
    m_queuedUrls.clear();
    LOG_INFO("[ImageLoader]" << "cache cleared");
}

void ImageLoader::clearMemoryCache()
{
    QMutexLocker lock(&m_mutex);
    m_downloadCache.clear();
    m_scaledCache.clear();
#if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
    QPixmapCache::clear();
#endif
    LOG_INFO("[ImageLoader]" << "memory cache cleared");
}

void ImageLoader::trimMemoryCache(qint64 maxBytes)
{
    QMutexLocker lock(&m_mutex);
    while (m_downloadCache.totalCost() + m_scaledCache.totalCost() > maxBytes &&
           (!m_downloadCache.isEmpty() || !m_scaledCache.isEmpty())) {
        if (!m_scaledCache.isEmpty()) {
            m_scaledCache.remove(m_scaledCache.keys().first());
        } else if (!m_downloadCache.isEmpty()) {
            m_downloadCache.remove(m_downloadCache.keys().first());
        }
    }
    LOG_DEBUG("[ImageLoader]" << "memory cache trimmed, downloadCost=" << m_downloadCache.totalCost()/1024
              << "KB, scaledCost=" << m_scaledCache.totalCost()/1024 << "KB");
}

ImageLoader::~ImageLoader()
{
    if (m_trimTimer) m_trimTimer->stop();
}

int ImageLoader::cacheCount() const
{
    QMutexLocker<QMutex> lock(&m_mutex);
    return m_downloadCache.size() + m_scaledCache.size();
}

qint64 ImageLoader::cacheBytes() const
{
    QMutexLocker<QMutex> lock(&m_mutex);
    return m_downloadCache.totalCost() + m_scaledCache.totalCost();
}

double ImageLoader::cacheHitRate() const
{
    QMutexLocker<QMutex> lock(&m_mutex);
    qint64 total = m_downloadCacheHits + m_scaledCacheHits + m_cacheMisses;
    if (total == 0) return 0.0;
    return static_cast<double>(m_downloadCacheHits + m_scaledCacheHits) / total;
}

void ImageLoader::scaleInBackground(const QString& url, const QImage& original, QSize wantedSize)
{
    QPointer<ImageLoader> self(this);
    (void)QtConcurrent::run([self, url, original, wantedSize]() {
        if (!self) return;
        QImage scaled = original.scaled(wantedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);

        QString scaledKey = self->scaledCacheKey(url, wantedSize);
        QMetaObject::invokeMethod(self, [self, scaledKey, scaled, url, wantedSize]() {
            if (!self) return;
            {
                QMutexLocker lock(&self->m_mutex);
                self->m_scaledCache.insert(scaledKey, new QImage(scaled), imageByteSize(scaled));
            }
            QPixmap pix = QPixmap::fromImage(scaled);
            QList<ImageCallback> callbacks;
            QString downloadKey = self->downloadCacheKey(url);
            {
                QMutexLocker lock(&self->m_mutex);
                if (self->m_pendingRequests.contains(downloadKey)) {
                    auto& requests = self->m_pendingRequests[downloadKey];
                    for (auto& pr : requests) {
                        if (pr.wantedSize == wantedSize) {
                            for (const auto& cb : pr.callbacks) {
                                callbacks.append(cb);
                            }
                            pr.callbacks.clear();
                        }
                    }
                    auto& reqs = self->m_pendingRequests[downloadKey];
                    reqs.erase(std::remove_if(reqs.begin(), reqs.end(),
                        [](const PendingRequest& r) { return r.callbacks.isEmpty(); }),
                        reqs.end());
                    if (reqs.isEmpty()) {
                        self->m_pendingRequests.remove(downloadKey);
                    }
                }
            }
            for (const auto& cb : callbacks) {
                if (cb) cb(pix);
            }
        }, Qt::QueuedConnection);
    });
}

void ImageLoader::dispatchCallbacks(const QString& url, const QImage& original)
{
    QString downloadKey = downloadCacheKey(url);
    QList<PendingRequest> requests;

    {
        QMutexLocker lock(&m_mutex);
        if (m_pendingRequests.contains(downloadKey)) {
            requests = m_pendingRequests.take(downloadKey);
        }
    }

    for (const auto& pr : requests) {
        QString scaledKey = scaledCacheKey(url, pr.wantedSize);

        bool needScale = false;
        {
            QMutexLocker lock(&m_mutex);
            if (auto* cached = m_scaledCache.object(scaledKey)) {
                QImage scaled = *cached;
                QPixmap pix = QPixmap::fromImage(scaled);
                QMetaObject::invokeMethod(this, [pix, callbacks = pr.callbacks]() {
                    for (const auto& cb : callbacks) {
                        if (cb) cb(pix);
                    }
                }, Qt::QueuedConnection);
                continue;
            }
            needScale = true;
        }

        if (needScale) {
            {
                QMutexLocker lock(&m_mutex);
                m_pendingRequests[downloadKey].append(pr);
            }
            scaleInBackground(url, original, pr.wantedSize);
        }
    }
}

void ImageLoader::finishDownload(const QString& url, const QImage& originalImage)
{
    QString downloadKey = downloadCacheKey(url);

    qint64 elapsedMs = 0;
    {
        QMutexLocker lock(&m_mutex);
        auto timerIt = m_requestTimers.find(downloadKey);
        if (timerIt != m_requestTimers.end()) {
            elapsedMs = timerIt->elapsed();
            m_requestTimers.erase(timerIt);
        }

        if (!originalImage.isNull()) {
            m_downloadCache.insert(downloadKey, new QImage(originalImage), imageByteSize(originalImage));
        }
        m_downloadingUrls.remove(downloadKey);
        m_inflightCount.fetch_sub(1);
    }

    if (!originalImage.isNull()) {
        saveToDisk(downloadKey, originalImage);
        LOG_DEBUG("[ImageLoader]" << "download complete, url=" << downloadKey
                  << "elapsed=" << elapsedMs << "ms"
                  << "originalSize=" << originalImage.size());
    }

    dispatchCallbacks(url, originalImage);

    if (!originalImage.isNull()) {
        QImage scaledDefault = originalImage.scaled(QSize(48, 48), Qt::KeepAspectRatio,
                                                    Qt::SmoothTransformation);
        QPixmap defaultPix = QPixmap::fromImage(scaledDefault);
        emit imageReady(url, defaultPix);
    }

    drainQueue();
}

void ImageLoader::onNetResponse(quint64 requestId, const NetResponse& response)
{
    RequestMeta meta;
    {
        QMutexLocker lock(&m_mutex);
        auto it = m_requestMetaMap.find(requestId);
        if (it == m_requestMetaMap.end()) return;
        meta = it.value();
        m_requestMetaMap.erase(it);
    }

    QImage result;
    if (response.isHttpOk() && !response.rawBody.isEmpty()) {
        result = parseImageData(response.rawBody);
    }

    finishDownload(meta.url, result);
}
'''

with open(r'g:\GitLocal\lzjGlobalVideo\client-qt-desktop\src\core\image\ImageLoader.cpp', 'w', encoding='utf-8') as f:
    f.write(content.strip())
print('File written successfully')
