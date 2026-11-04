/**
 * @file ImageLoader.h
 * @brief 异步图片加载器（Flyweight + Proxy + ThreadPool 模式）
 *
 * 设计意图：
 *  - 所有图片下载、解析、ICCP 剥离、缩放、磁盘 IO 均在专用 QThreadPool 后台线程执行
 *  - 主线程仅接收处理完成的 QPixmap，直接渲染
 *  - 三级缓存架构：
 *    第一层（磁盘缓存）：key=URL MD5，存储原图 PNG（LRU 文件数）
 *    第二层（原图内存缓存）：key=URL，存储 QImage（LRU 内存，60MB）
 *    第三层（缩放内存缓存）：key=URL_size，存储 QImage（LRU 内存，40MB）
 *  - ★ 关键修复：m_scaledCache 改为存储 QImage（CPU 内存）而非 QPixmap（GPU 内存），
 *    防止 GPU 资源耗尽；仅 dispatch 时调用 QPixmap::fromImage 转换为 GUI 线程的 QPixmap
 *  - ★ 线程安全：所有共享容器（m_downloadCache/m_scaledCache/m_downloadingUrls/
 *    m_pendingRequests/m_requestTimers）访问都在 m_mutex 保护下
 *  - ★ 防串图：调用方在回调中需校验 label->property("coverUrl") == url，
 *    控件复用时丢弃过期回调
 *  - ★ 后台清理：trimDiskCache 由定时器（每小时一次）触发，不再每次下载后扫盘
 *  - 损坏图片自动兜底占位图（Proxy）：屏蔽 libpng 警告
 *  - ★ v2 优化：专用 m_threadPool（不污染全局），按 url 取消（不影响其他 widget），
 *    磁盘 IO / 图片解码 / PNG 编码全部移出主线程与全局锁
 *  - ★ v3 优化：批量回调合并（Batch Callback Coalescer）
 *    所有缓存命中/缩放完成的回调统一入队 m_pendingCallbacks，由 16ms 定时器
 *    （60fps）批量 flush 到主线程。100 张图缓存命中 = 1 次事件处理 = 1 次 repaint，
 *    彻底消除 paintEvent 风暴。maxInflight 降到 4 减少回调密度。
 *
 * 使用范式（通过 ApplicationContext 获取实例）：
 *   imageLoader->loadCover(url, [label, url](const QPixmap& pix) {
 *       if (label->property("coverUrl") != url) return;  // 防串图
 *       if (!pix.isNull()) label->setPixmap(pix);
 *   });
 *
 * 设计模式：
 *   - Flyweight Pattern：缓存复用已加载的图片
 *   - Proxy Pattern：占位图作为真实图片的代理
 *   - Thread Pool Pattern：专用线程池处理耗时操作
 *   - Singleton Pattern：全局唯一实例（通过 ApplicationContext）
 */

#pragma once

#include <QObject>
#include <QPixmap>
#include <QImage>
#include <QCache>
#include <QMutex>
#include <QHash>
#include <QSet>
#include <QQueue>
#include <QElapsedTimer>
#include <QTimer>
#include <QVector>
#include <QPair>
#include <QStandardPaths>
#include <QThreadPool>
#include <atomic>

class NetworkService;
struct NetResponse;

/**
 * @class ImageLoader
 * @brief 异步图片加载器
 *
 * 核心特性：
 * - 三级缓存架构（磁盘 → 原图内存 → 缩放内存）
 * - 专用线程池处理耗时操作（下载、解码、缩放、写盘）
 * - 批量回调合并（Coalescer 模式），避免 paintEvent 风暴
 * - 线程安全（所有共享容器由 mutex 保护）
 * - 防串图机制（调用方需校验 URL）
 * - 按 URL 取消请求（不影响其他 widget）
 * - 损坏图片自动兜底占位图
 */
class ImageLoader : public QObject
{
    Q_OBJECT
public:
    /**
     * @brief 构造函数
     * @param net 网络服务（用于图片下载）
     * @param parent 父对象
     */
    explicit ImageLoader(NetworkService* net, QObject* parent = nullptr);

    /** @brief 析构函数 */
    ~ImageLoader() override;

    ImageLoader(const ImageLoader&) = delete;
    ImageLoader& operator=(const ImageLoader&) = delete;

    /** @brief 图片加载回调类型 */
    using ImageCallback = std::function<void(const QPixmap& pix)>;

    /**
     * @brief 异步加载封面图片
     * @param url 图片 URL
     * @param callback GUI 线程回调（注意校验控件 URL 防串图）
     * @param wantedSize 期望尺寸（用于预缩放）
     */
    void loadCover(const QString& url, ImageCallback callback, QSize wantedSize = QSize(48, 48));

    /**
     * @brief 异步加载封面图片（方形尺寸）
     * @param url 图片 URL
     * @param callback GUI 线程回调
     * @param size 期望尺寸（正方形）
     */
    void loadCover(const QString& url, ImageCallback callback, int size);

    /**
     * @brief 预加载图片（不绑定回调，仅填充缓存）
     * @param url 图片 URL
     * @param wantedSize 期望尺寸
     */
    void preload(const QString& url, QSize wantedSize = QSize(48, 48));

    /**
     * @brief 获取占位图片
     * @param size 尺寸（正方形）
     * @return 占位图片
     */
    static QPixmap placeholderPixmap(int size = 48);

    /** @brief 清空所有缓存（内存 + 磁盘） */
    void clearCache();

    /** @brief 清空内存缓存 */
    void clearMemoryCache();

    /**
     * @brief 修剪内存缓存
     * @param maxBytes 最大内存占用（默认 40MB）
     */
    void trimMemoryCache(qint64 maxBytes = 40 * 1024 * 1024);

    /** @brief 取消所有待处理请求（清空全局 waiters，用于全局重置） */
    void cancelRequests();

    /**
     * @brief 按 URL 取消请求（仅取消指定 url 集合的 waiters，不影响其他 widget）
     * @param urls 要取消的 URL 集合
     */
    void cancelRequests(const QSet<QString>& urls);

    /** @brief 取消待处理的队列请求 */
    void cancelPendingRequests();

    /** @brief 获取缓存图片数量 */
    int cacheCount() const;

    /** @brief 获取缓存占用字节数 */
    qint64 cacheBytes() const;

    /** @brief 获取缓存命中率 */
    double cacheHitRate() const;

signals:
    /**
     * @brief 图片加载完成信号
     * @param url 图片 URL
     * @param pixmap 加载的图片
     */
    void imageReady(const QString& url, QPixmap pixmap);

private:
    /**
     * @struct RequestMeta
     * @brief 请求元数据
     */
    struct RequestMeta {
        QString url;          ///< 请求 URL
        QSize wantedSize;     ///< 期望尺寸
        QString tag;          ///< 请求标签
    };

    /**
     * @struct PendingCallback
     * @brief 批量回调项（缓存命中/缩放完成都入队，由 batchFlushTimer 统一派发）
     */
    struct PendingCallback {
        ImageCallback cb;     ///< 回调函数
        QImage img;           ///< 已缩放的 QImage（可能为空表示失败）
        QString url;          ///< 图片 URL
    };

    /**
     * @struct QueuedUrl
     * @brief 队列中的 URL 请求
     */
    struct QueuedUrl {
        QString url;          ///< 图片 URL
        QSize wantedSize;     ///< 期望尺寸
    };

    /**
     * @brief 生成下载缓存键
     * @param url 图片 URL
     * @return 缓存键
     */
    QString downloadCacheKey(const QString& url) const;

    /**
     * @brief 生成缩放缓存键
     * @param url 图片 URL
     * @param size 缩放尺寸
     * @return 缓存键
     */
    QString scaledCacheKey(const QString& url, const QSize& size) const;

    /**
     * @brief 获取磁盘缓存文件路径
     * @param key 缓存键
     * @param type 缓存类型
     * @return 文件路径
     */
    QString diskCacheFilePath(const QString& key, const QString& type) const;

    /**
     * @brief 调度缩放任务
     * @param url 图片 URL
     * @param original 原始图片
     * @param wantedSize 期望尺寸
     * @param callback 回调函数
     */
    void scheduleScale(const QString& url, const QImage& original, QSize wantedSize, ImageCallback callback);

    /**
     * @brief 入队批量回调（线程安全，可在任意线程调用）
     * @param cb 回调函数
     * @param img 已缩放的图片
     * @param url 图片 URL
     */
    void enqueueCallback(ImageCallback cb, const QImage& img, const QString& url);

    /** @brief 调度批量 flush（16ms 后执行，合并所有 pending 回调为一次主线程事件） */
    void scheduleBatchFlush();

    /** @brief 批量 flush：在主线程一次性处理所有 pending 回调 */
    void flushPendingCallbacks();

    /**
     * @brief 异步磁盘加载（后台线程，避免主线程持锁阻塞）
     * @param url 图片 URL
     * @param downloadKey 下载缓存键
     * @param wantedSize 期望尺寸
     * @param callback 回调函数
     */
    void loadFromDiskAsync(const QString& url, const QString& downloadKey,
                           QSize wantedSize, ImageCallback callback);

    /**
     * @brief 异步保存到磁盘（后台线程，PNG 编码不在主线程）
     * @param key 缓存键
     * @param type 缓存类型
     * @param img 图片
     */
    void saveToDiskAsync(const QString& key, const QString& type, const QImage& img);

    /** @brief 定时触发磁盘缓存清理 */
    void onTrimTimer();

    /**
     * @brief 网络响应处理（仅做轻量调度，重活全部转后台线程）
     * @param requestId 请求 ID
     * @param response 网络响应
     */
    void onNetResponse(quint64 requestId, const NetResponse& response);

    /**
     * @brief 完成下载（处理下载后的图片，入队缩放）
     * @param url 图片 URL
     * @param originalImage 原始图片
     */
    void finishDownload(const QString& url, const QImage& originalImage);

    /** @brief 处理请求队列 */
    void drainQueue();

    /**
     * @brief 标准化 URL
     * @param url 原始 URL
     * @return 标准化后的 URL
     */
    QString normalizeUrl(const QString& url) const;

    NetworkService* m_net = nullptr;           ///< 网络服务

    QThreadPool* m_threadPool = nullptr;       ///< 专用线程池（不污染全局）
    QCache<QString, QImage> m_downloadCache;   ///< 原图内存缓存（60MB）
    QCache<QString, QImage> m_scaledCache;     ///< 缩放内存缓存（40MB）

    QSet<QString> m_downloadingUrls;           ///< 正在下载的 URL 集合
    mutable QMutex m_mutex;                    ///< 线程安全互斥锁
    QHash<QString, QVector<QPair<QSize, ImageCallback>>> m_waiters; ///< 等待回调集合
    QHash<quint64, RequestMeta> m_requestMetaMap; ///< 请求元数据映射

    QList<QueuedUrl> m_requestQueue;           ///< 请求队列
    QSet<QString> m_queuedUrls;                ///< 已入队的 URL 集合
    int m_maxInflight = 4;                     ///< 最大并发请求数（v3: 6→4）
    int m_maxQueueSize = 200;                  ///< 最大队列长度
    std::atomic<int> m_inflightCount{0};       ///< 当前并发数

    mutable qint64 m_downloadCacheHits = 0;    ///< 下载缓存命中数
    mutable qint64 m_scaledCacheHits = 0;      ///< 缩放缓存命中数
    mutable qint64 m_cacheMisses = 0;          ///< 缓存未命中数

    QTimer* m_trimTimer = nullptr;             ///< 磁盘缓存清理定时器

    QVector<PendingCallback> m_pendingCallbacks; ///< 批量回调队列
    bool m_batchFlushScheduled = false;        ///< 是否已调度批量 flush
};