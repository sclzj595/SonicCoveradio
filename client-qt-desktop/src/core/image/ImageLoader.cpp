#include "ImageLoader.h"
#include "core/network/NetworkService.h"
#include "core/network/NetworkTypes.h"
#include "utils/Logger.hpp"

#include <QFile>
#include <QDir>
#include <QCryptographicHash>
#include <QTimer>
#include <QPixmap>
#include <QImageReader>
#include <QBuffer>
#include <QApplication>
#include <QRunnable>

namespace {
constexpr qint64 kDownloadCacheMaxBytes = 24 * 1024 * 1024;
constexpr qint64 kScaledCacheMaxBytes = 16 * 1024 * 1024;
constexpr int kDefaultInflight = 4;  // ★ v3: 6→4，降低回调密度
constexpr int kMaxQueueSize = 200;
constexpr int kDiskCacheMaxFiles = 500;
constexpr int kTrimIntervalMinutes = 60;

/// ★ 专用线程池大小：仅用于图片解码 / 缩放 / 磁盘 IO，避免与全局池争抢
constexpr int kImageThreadPoolThreads = 4;

/// ★ 批量回调 flush 间隔（16ms ≈ 60fps）
/// 所有缓存命中/缩放完成的回调在此周期内累积，一次性派发到主线程
constexpr int kBatchFlushIntervalMs = 16;

/// ★ 单次 flush 最大回调数（防止极端场景主线程卡帧）
/// 超出部分留到下一帧处理
constexpr int kBatchFlushMaxPerFrame = 32;
}

ImageLoader::ImageLoader(NetworkService* net, QObject* parent)
    : QObject(parent)
    , m_net(net)
{
    m_downloadCache.setMaxCost(kDownloadCacheMaxBytes);
    m_scaledCache.setMaxCost(kScaledCacheMaxBytes);
    m_maxInflight = kDefaultInflight;

    connect(m_net, &NetworkService::responseReceived,
            this, &ImageLoader::onNetResponse, Qt::QueuedConnection);

    // ★ 专用线程池：不再污染 QThreadPool::globalInstance()
    m_threadPool = new QThreadPool(this);
    m_threadPool->setMaxThreadCount(kImageThreadPoolThreads);
    m_threadPool->setObjectName("ImageLoaderThreadPool");

    m_trimTimer = new QTimer(this);
    m_trimTimer->setInterval(kTrimIntervalMinutes * 60 * 1000);
    connect(m_trimTimer, &QTimer::timeout, this, &ImageLoader::onTrimTimer);
    m_trimTimer->start();

    LOG_INFO("[ImageLoader] ctor: downloadCache=" << kDownloadCacheMaxBytes / 1024 / 1024 << "MB, "
             << "scaledCache=" << kScaledCacheMaxBytes / 1024 / 1024 << "MB, "
             << "total=" << (kDownloadCacheMaxBytes + kScaledCacheMaxBytes) / 1024 / 1024 << "MB, "
             << "maxInflight=" << m_maxInflight
             << ", threadPool=" << kImageThreadPoolThreads);
}

ImageLoader::~ImageLoader()
{
    // 等待后台任务完成，避免访问已释放的 this
    if (m_threadPool) {
        m_threadPool->clear();
        m_threadPool->waitForDone(3000);
    }
    clearCache();
}

QPixmap ImageLoader::placeholderPixmap(int size)
{
    QPixmap pix(size, size);
    pix.fill(QColor(26, 29, 35));
    return pix;
}

QString ImageLoader::normalizeUrl(const QString& url) const
{
    QString u = url.trimmed();
    if (u.startsWith("//")) u.prepend("https:");
    return u;
}

QString ImageLoader::downloadCacheKey(const QString& url) const
{
    QByteArray hash = QCryptographicHash::hash(url.toUtf8(), QCryptographicHash::Md5);
    return hash.toHex();
}

QString ImageLoader::scaledCacheKey(const QString& url, const QSize& size) const
{
    return downloadCacheKey(url) + "_" + QString::number(size.width()) + "x" + QString::number(size.height());
}

QString ImageLoader::diskCacheFilePath(const QString& key, const QString& type) const
{
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    cacheDir += "/images/" + type;
    QDir().mkpath(cacheDir);
    return cacheDir + "/" + key + ".png";
}

// ============================================================
// ★ 异步保存到磁盘：PNG 编码 + 写盘在后台线程
// ============================================================
void ImageLoader::saveToDiskAsync(const QString& key, const QString& type, const QImage& img)
{
    // QImage 是隐式共享的，按值捕获即可
    QRunnable* runnable = QRunnable::create([this, key, type, img]() {
        QString path = diskCacheFilePath(key, type);
        if (!img.save(path, "PNG")) {
            LOG_WARN("[ImageLoader] saveToDisk (async) failed: " << path);
            QFile::remove(path);
        }
    });

    runnable->setAutoDelete(true);
    m_threadPool->start(runnable);
}

void ImageLoader::onTrimTimer()
{
    // 磁盘清理也走后台线程
    QRunnable* runnable = QRunnable::create([]() {
        QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
        cacheDir += "/images";
        QDir dir(cacheDir);
        if (!dir.exists()) return;

        QStringList types = {"cover", "artist", "playlist"};
        for (const QString& type : types) {
            QDir typeDir = dir;
            if (!typeDir.cd(type)) continue;

            QFileInfoList files = typeDir.entryInfoList(QDir::Files, QDir::Time);
            if (files.size() <= kDiskCacheMaxFiles) continue;

            int toRemove = files.size() - kDiskCacheMaxFiles;
            for (int i = files.size() - 1; i >= 0 && toRemove > 0; --i) {
                QFile::remove(files[i].absoluteFilePath());
                --toRemove;
            }
        }
    });
    runnable->setAutoDelete(true);
    m_threadPool->start(runnable);
}

// ============================================================
// loadCover：所有重活转后台，主线程仅做轻量缓存查询
//   ★ v3: 缓存命中不再直接 dispatchCallback，而是入队批量 flush
// ============================================================
void ImageLoader::loadCover(const QString& url, ImageCallback callback, QSize wantedSize)
{
    if (url.isEmpty()) {
        // 空 URL 也走批量队列，保证回调时序一致
        enqueueCallback(callback, QImage(), QString());
        return;
    }

    QString normalized = normalizeUrl(url);
    QString scaledKey = scaledCacheKey(normalized, wantedSize);
    QString downloadKey = downloadCacheKey(normalized);

    // —— 主线程：仅查内存缓存（快速路径） ——
    {
        QMutexLocker locker(&m_mutex);

        // 缩放缓存命中：入队批量回调（不再直接 dispatch）
        if (m_scaledCache.contains(scaledKey)) {
            ++m_scaledCacheHits;
            QImage img = *m_scaledCache[scaledKey];
            locker.unlock();
            enqueueCallback(callback, img, normalized);
            LOG_DEBUG("[ImageLoader] scaledCache hit (batched): " << url.left(60));
            return;
        }

        // 原图缓存命中：调度缩放（后台线程做缩放，完成后入队）
        if (m_downloadCache.contains(downloadKey)) {
            ++m_downloadCacheHits;
            QImage original = *m_downloadCache[downloadKey];
            locker.unlock();
            LOG_DEBUG("[ImageLoader] downloadCache hit, scheduling scale: " << url.left(60));
            scheduleScale(normalized, original, wantedSize, callback);
            return;
        }

        // 已在下载中：加入 waiters
        if (m_downloadingUrls.contains(normalized)) {
            ++m_cacheMisses;
            m_waiters[normalized].append({wantedSize, callback});
            LOG_DEBUG("[ImageLoader] already downloading, added to waiters. url=" << url.left(60)
                      << ", waiters=" << m_waiters[normalized].size());
            return;
        }

        // 已在磁盘加载中（queuedUrls 用作 disk-load-in-progress 标记）：加入 waiters
        if (m_queuedUrls.contains(normalized)) {
            ++m_cacheMisses;
            m_waiters[normalized].append({wantedSize, callback});
            return;
        }

        // —— 缓存未命中：标记为 queued（防止重复触发磁盘加载），释放锁后异步读盘 ——
        ++m_cacheMisses;
        m_queuedUrls.insert(normalized);
    }

    // ★ 异步磁盘加载（不在主线程持锁做 IO）
    loadFromDiskAsync(normalized, downloadKey, wantedSize, callback);
}

void ImageLoader::loadCover(const QString& url, ImageCallback callback, int size)
{
    loadCover(url, callback, QSize(size, size));
}

void ImageLoader::preload(const QString& url, QSize wantedSize)
{
    loadCover(url, [](const QPixmap&){}, wantedSize);
}

// ============================================================
// scheduleScale：后台线程做 SmoothTransformation
//   ★ v3: 缩放完成后入队批量回调，不再独立 invokeMethod
// ============================================================
void ImageLoader::scheduleScale(const QString& url, const QImage& original,
                                QSize wantedSize, ImageCallback callback)
{
    struct ScaleTask {
        QString url;
        QImage original;
        QSize wantedSize;
        ImageCallback callback;
    };

    auto* task = new ScaleTask{url, original, wantedSize, callback};
    QRunnable* runnable = QRunnable::create([this, task]() {
        // —— 后台线程：高质量缩放 ——
        QImage scaled = task->original.scaled(task->wantedSize,
                                              Qt::KeepAspectRatioByExpanding,
                                              Qt::SmoothTransformation);

        // 居中裁剪到正方形（保持视觉一致性）
        if (scaled.width() != task->wantedSize.width() ||
            scaled.height() != task->wantedSize.height()) {
            QRect srcRect = scaled.rect();
            QRect targetRect(0, 0, task->wantedSize.width(), task->wantedSize.height());
            srcRect.moveCenter(targetRect.center());
            scaled = scaled.copy(srcRect);
        }

        QString key = scaledCacheKey(task->url, task->wantedSize);

        {
            QMutexLocker locker(&m_mutex);
            m_scaledCache.insert(key, new QImage(scaled), scaled.sizeInBytes());
        }

        // ★ v3: 入队批量回调（不再独立 invokeMethod）
        //   回到主线程事件循环时入队，由 batchFlushTimer 统一派发
        QMetaObject::invokeMethod(this, [this, url = task->url, scaled, cb = task->callback]() {
            enqueueCallback(cb, scaled, url);
        }, Qt::QueuedConnection);

        delete task;
    });

    runnable->setAutoDelete(true);
    m_threadPool->start(runnable);
}

// ============================================================
// ★ enqueueCallback：入队批量回调（线程安全）
//   任意线程可调用，通过 m_mutex 保护 m_pendingCallbacks
//   入队后调度 16ms 定时器批量 flush
// ============================================================
void ImageLoader::enqueueCallback(ImageCallback cb, const QImage& img, const QString& url)
{
    {
        QMutexLocker locker(&m_mutex);
        m_pendingCallbacks.append({cb, img, url});
    }
    scheduleBatchFlush();
}

// ============================================================
// ★ scheduleBatchFlush：调度批量 flush（去重，16ms 内只调度一次）
//   必须在主线程调用（QTimer::singleShot 需主线程）
//   若从后台线程调用，通过 QueuedConnection 转主线程
// ============================================================
void ImageLoader::scheduleBatchFlush()
{
    if (m_batchFlushScheduled) return;

    // 确保在主线程调度 timer（QTimer 必须在所属线程启动）
    if (QThread::currentThread() != this->thread()) {
        QMetaObject::invokeMethod(this, [this]() { scheduleBatchFlush(); }, Qt::QueuedConnection);
        return;
    }

    m_batchFlushScheduled = true;
    QTimer::singleShot(kBatchFlushIntervalMs, this, [this]() {
        m_batchFlushScheduled = false;
        flushPendingCallbacks();
    });
}

// ============================================================
// ★ flushPendingCallbacks：批量处理所有 pending 回调
//   核心优化：100 次 setPixmap 在一个事件内完成
//   Qt 会合并 update() → 仅触发 1 次 repaint
//   单帧最多处理 kBatchFlushMaxPerFrame 个，超出留到下一帧
// ============================================================
void ImageLoader::flushPendingCallbacks()
{
    QVector<PendingCallback> callbacks;
    {
        QMutexLocker locker(&m_mutex);
        if (m_pendingCallbacks.isEmpty()) return;

        // 单帧限量处理，避免极端场景卡帧
        int takeCount = std::min(static_cast<int>(m_pendingCallbacks.size()), kBatchFlushMaxPerFrame);
        // 注意：takeFirst 是 O(n)，但对于 ≤32 的量级可接受
        // 若需更高效可改用偏移量，但会改变回调顺序
        for (int i = 0; i < takeCount; ++i) {
            callbacks.append(m_pendingCallbacks.takeFirst());
        }

        // 还有剩余：调度下一帧
        if (!m_pendingCallbacks.isEmpty()) {
            // 递归调度（m_batchFlushScheduled 已重置，可再次调度）
            // 但这里持锁不能调 scheduleBatchFlush（它会检查 m_batchFlushScheduled）
            // 先释放锁再调度
        }
    }

    // —— 主线程：批量执行回调 ——
    // QPixmap::fromImage + cb(setPixmap) 在一个事件内完成
    // Qt 会合并所有 update() 为一次 repaint
    for (const auto& pc : callbacks) {
        QPixmap pix = QPixmap::fromImage(pc.img);
        pc.cb(pix);
        if (!pc.url.isEmpty()) {
            emit imageReady(pc.url, pix);
        }
    }

    // 如果还有剩余回调，调度下一帧
    {
        QMutexLocker locker(&m_mutex);
        bool hasRemaining = !m_pendingCallbacks.isEmpty();
        locker.unlock();
        if (hasRemaining) {
            scheduleBatchFlush();
        }
    }
}

// ============================================================
// ★ 异步磁盘加载：移出主线程 + 不持有 m_mutex
//    磁盘命中：直接 scheduleScale（无需注册 waiter）
//    磁盘未命中：注册 waiter + 启动网络下载
// ============================================================
void ImageLoader::loadFromDiskAsync(const QString& url, const QString& downloadKey,
                                     QSize wantedSize, ImageCallback callback)
{
    QString type = "cover";
    QRunnable* runnable = QRunnable::create([this, url, downloadKey, type, wantedSize, callback]() {
        // —— 后台线程：读盘 + 解码 ——
        QString path = diskCacheFilePath(downloadKey, type);
        QImage diskImg;
        if (QFile::exists(path)) {
            QImageReader reader(path);
            reader.setAutoTransform(true);
            diskImg = reader.read();
        }

        // —— 回到主线程：根据磁盘命中/未命中分别处理 ——
        QMetaObject::invokeMethod(this, [this, url, downloadKey, diskImg, wantedSize, callback]() {
            QMutexLocker locker(&m_mutex);

            // 清除 queuedUrls 标记
            m_queuedUrls.remove(url);

            if (!diskImg.isNull()) {
                // 磁盘命中：插入缓存 + 直接派发（不需要 waiter）
                ++m_downloadCacheHits;
                m_downloadCache.insert(downloadKey, new QImage(diskImg), diskImg.sizeInBytes());
                LOG_DEBUG("[ImageLoader] diskCache hit (async): " << url.left(60));

                // 检查是否有其他 waiters 在等这个 url（并发场景）
                auto it = m_waiters.find(url);
                if (it != m_waiters.end()) {
                    // 有其他 waiters：用 finishDownload 派发所有
                    locker.unlock();
                    finishDownload(url, diskImg);
                } else {
                    // 无其他 waiters：直接调度缩放
                    locker.unlock();
                    scheduleScale(url, diskImg, wantedSize, callback);
                }
                return;
            }

            // 磁盘未命中：注册 waiter + 启动网络下载
            m_downloadingUrls.insert(url);
            m_waiters[url].append({wantedSize, callback});

            if (m_inflightCount.load() < m_maxInflight) {
                m_inflightCount.fetch_add(1);
                quint64 netReqId = m_net->send(NetRequest::makeGet(0, url, "image-cover"));
                m_requestMetaMap[netReqId] = {url, wantedSize, "cover"};
                LOG_DEBUG("[ImageLoader] disk miss, start download reqId=" << netReqId
                          << ", url=" << url.left(60));
            } else {
                m_requestQueue.append({url, wantedSize});
                m_queuedUrls.insert(url);  // 重新标记为 queued
                LOG_DEBUG("[ImageLoader] disk miss, inflight full, queued url=" << url.left(60));
            }
        }, Qt::QueuedConnection);
    });

    runnable->setAutoDelete(true);
    m_threadPool->start(runnable);
}

// ============================================================
// onNetResponse：主线程轻量调度，重活转后台
// ============================================================
void ImageLoader::onNetResponse(quint64 requestId, const NetResponse& response)
{
    QString url;
    QString tag;
    QByteArray body;

    {
        QMutexLocker locker(&m_mutex);
        auto it = m_requestMetaMap.find(requestId);
        if (it == m_requestMetaMap.end()) {
            LOG_WARN("[ImageLoader] response for unknown reqId=" << requestId);
            return;
        }
        RequestMeta meta = it.value();
        m_requestMetaMap.erase(it);

        url = meta.url;
        tag = meta.tag;
        m_downloadingUrls.remove(url);
        m_inflightCount.fetch_sub(1);
    }

    // 只缓存 HTTP 200 的 body
    if (response.isHttpOk() && !response.rawBody.isEmpty()) {
        body = response.rawBody;
    }

    // ★ 转后台线程做解码 + 缓存 + 派发（不在主线程持锁解码 2.6MB 图片）
    QRunnable* runnable = QRunnable::create([this, url, body, tag]() {
        // —— 后台线程：解码图片 ——
        QImage original;
        if (!body.isEmpty()) {
            original.loadFromData(body);
        }

        QString downloadKey = downloadCacheKey(url);

        // —— 回到主线程：插入缓存 + 异步写盘 + 通知 waiters ——
        QMetaObject::invokeMethod(this, [this, url, original, downloadKey, tag]() {
            QMutexLocker locker(&m_mutex);

            if (!original.isNull()) {
                m_downloadCache.insert(downloadKey, new QImage(original), original.sizeInBytes());
            }

            LOG_DEBUG("[ImageLoader] onNetworkDataReady: url=" << url.left(60)
                      << ", original.isNull=" << original.isNull());

            // finishDownload 内部用 invokeMethod 异步派发，不会重入锁
            finishDownload(url, original);

            // 异步写盘（不持锁、不在主线程）
            if (!original.isNull()) {
                locker.unlock();
                saveToDiskAsync(downloadKey, tag, original);
            }
        }, Qt::QueuedConnection);
    });

    runnable->setAutoDelete(true);
    m_threadPool->start(runnable);

    // 派发下一个队列请求
    drainQueue();
}

// ============================================================
// finishDownload：派发 waiters（调用方持锁，本函数不再加/解锁）
//   ★ v3: 缓存命中路径改为入队批量回调，不再独立 invokeMethod
//   需要缩放的路径仍用 invokeMethod 调度 scheduleScale（它会入队）
// ============================================================
void ImageLoader::finishDownload(const QString& url, const QImage& original)
{
    // 注意：调用方已持有 m_mutex，此处不再加锁

    auto waitersIt = m_waiters.find(url);
    if (waitersIt == m_waiters.end()) {
        LOG_DEBUG("[ImageLoader] finishDownload no waiters: " << url.left(60));
        return;
    }

    QVector<QPair<QSize, ImageCallback>> waiters = waitersIt.value();
    m_waiters.erase(waitersIt);

    LOG_DEBUG("[ImageLoader] finishDownload: url=" << url.left(60)
              << ", waiters=" << waiters.size()
              << ", original.isNull=" << original.isNull());

    if (original.isNull()) {
        // 失败：空 pixmap 入队批量回调
        for (const auto& pair : waiters) {
            m_pendingCallbacks.append({pair.second, QImage(), url});
        }
        return;
    }

    // 成功：分类处理
    for (const auto& pair : waiters) {
        QSize size = pair.first;
        ImageCallback cb = pair.second;
        QString scaledKey = scaledCacheKey(url, size);

        if (m_scaledCache.contains(scaledKey)) {
            // 缩放缓存命中：入队批量回调（不再独立 invokeMethod）
            QImage img = *m_scaledCache[scaledKey];
            m_pendingCallbacks.append({cb, img, url});
        } else {
            // 需要缩放：通过 QueuedConnection 调度 scheduleScale
            // scheduleScale 完成后会入队批量回调
            QImage origCopy = original;  // 隐式共享，按值捕获
            QMetaObject::invokeMethod(this, [this, url, origCopy, size, cb]() {
                scheduleScale(url, origCopy, size, cb);
            }, Qt::QueuedConnection);
        }
    }

    // ★ 如果有入队的回调，调度批量 flush
    // 通过 QueuedConnection 确保在主线程执行（调用方可能持锁）
    QMetaObject::invokeMethod(this, [this]() {
        scheduleBatchFlush();
    }, Qt::QueuedConnection);
}

// ============================================================
// drainQueue：启动队列中的下载
// ============================================================
void ImageLoader::drainQueue()
{
    QMutexLocker locker(&m_mutex);
    while (!m_requestQueue.isEmpty() && m_inflightCount.load() < m_maxInflight) {
        QueuedUrl queued = m_requestQueue.takeFirst();
        m_queuedUrls.remove(queued.url);

        QString downloadKey = downloadCacheKey(queued.url);
        if (m_downloadCache.contains(downloadKey)) {
            QImage original = *m_downloadCache[downloadKey];
            // 缓存命中：派发 waiters（finishDownload 内部用 invokeMethod 异步派发，不会重入锁）
            finishDownload(queued.url, original);
            continue;
        }

        m_downloadingUrls.insert(queued.url);
        m_inflightCount.fetch_add(1);

        quint64 netReqId = m_net->send(NetRequest::makeGet(0, queued.url, "image-cover"));
        m_requestMetaMap[netReqId] = {queued.url, queued.wantedSize, "cover"};

        LOG_DEBUG("[ImageLoader] drainQueue: started download reqId=" << netReqId
                  << ", url=" << queued.url.left(60)
                  << ", inflight=" << m_inflightCount.load());
    }
}

void ImageLoader::clearCache()
{
    clearMemoryCache();
    QString cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    cacheDir += "/images";
    QDir dir(cacheDir);
    dir.removeRecursively();
}

void ImageLoader::clearMemoryCache()
{
    QMutexLocker locker(&m_mutex);
    m_downloadCache.clear();
    m_scaledCache.clear();
    m_waiters.clear();
    m_requestQueue.clear();
    m_queuedUrls.clear();
    m_downloadingUrls.clear();
    m_requestMetaMap.clear();
    // ★ v3: 同时清空待 flush 的回调，防止已销毁 widget 的回调被执行
    m_pendingCallbacks.clear();
}

// ============================================================
// cancelRequests：全量取消（保留语义，但不再误伤：仅清 waiters/queue）
//   ★ v3: 同时清空 pending callbacks
// ============================================================
void ImageLoader::cancelRequests()
{
    QMutexLocker locker(&m_mutex);
    m_waiters.clear();
    m_requestQueue.clear();
    m_queuedUrls.clear();
    m_pendingCallbacks.clear();
    m_requestMetaMap.clear();
    LOG_INFO("[ImageLoader] cancelRequests: cleared all pending requests, waiters, callbacks and requestMetaMap");
}

// ============================================================
// ★ cancelRequests(urls)：按 URL 取消（不影响其他 widget）
//   ★ v3: 同时从 pending callbacks 中移除对应 url
// ============================================================
void ImageLoader::cancelRequests(const QSet<QString>& urls)
{
    if (urls.isEmpty()) return;

    QMutexLocker locker(&m_mutex);
    for (const QString& url : urls) {
        m_waiters.remove(url);
    }

    auto it = m_requestQueue.begin();
    while (it != m_requestQueue.end()) {
        if (urls.contains(it->url)) {
            m_queuedUrls.remove(it->url);
            it = m_requestQueue.erase(it);
        } else {
            ++it;
        }
    }

    auto metaIt = m_requestMetaMap.begin();
    while (metaIt != m_requestMetaMap.end()) {
        if (urls.contains(metaIt.value().url)) {
            metaIt = m_requestMetaMap.erase(metaIt);
        } else {
            ++metaIt;
        }
    }

    auto cbIt = m_pendingCallbacks.begin();
    while (cbIt != m_pendingCallbacks.end()) {
        if (urls.contains(cbIt->url)) {
            cbIt = m_pendingCallbacks.erase(cbIt);
        } else {
            ++cbIt;
        }
    }

    LOG_INFO("[ImageLoader] cancelRequests(urls): canceled " << urls.size()
             << " urls, remaining waiters=" << m_waiters.size()
             << ", queue=" << m_requestQueue.size()
             << ", pendingCallbacks=" << m_pendingCallbacks.size());
}

void ImageLoader::cancelPendingRequests()
{
    QMutexLocker locker(&m_mutex);
    m_requestQueue.clear();
    m_queuedUrls.clear();
    LOG_INFO("[ImageLoader] cancelPendingRequests: cleared queue, size=" << m_requestQueue.size());
}

void ImageLoader::trimMemoryCache(qint64 maxBytes)
{
    QMutexLocker locker(&m_mutex);
    m_downloadCache.setMaxCost(maxBytes / 2);
    m_scaledCache.setMaxCost(maxBytes / 2);
}

int ImageLoader::cacheCount() const
{
    QMutexLocker locker(&m_mutex);
    return m_downloadCache.size() + m_scaledCache.size();
}

qint64 ImageLoader::cacheBytes() const
{
    QMutexLocker locker(&m_mutex);
    qint64 total = 0;
    const auto downloadKeys = m_downloadCache.keys();
    for (const QString& key : downloadKeys) {
        QImage* img = m_downloadCache.object(key);
        if (img) total += img->sizeInBytes();
    }
    const auto scaledKeys = m_scaledCache.keys();
    for (const QString& key : scaledKeys) {
        QImage* img = m_scaledCache.object(key);
        if (img) total += img->sizeInBytes();
    }
    return total;
}

double ImageLoader::cacheHitRate() const
{
    QMutexLocker locker(&m_mutex);
    qint64 total = m_downloadCacheHits + m_scaledCacheHits + m_cacheMisses;
    if (total == 0) return 0.0;
    return (m_downloadCacheHits + m_scaledCacheHits) / (double)total;
}
