#pragma once

#include <QObject>
#include <QTimer>
#include <QElapsedTimer>

class ImageLoader;

class MemoryMonitor : public QObject
{
    Q_OBJECT
public:
    explicit MemoryMonitor(ImageLoader* imageLoader, QObject* parent = nullptr);
    ~MemoryMonitor() = default;

    void start();
    void stop();
    void setInterval(int seconds);

    struct Metrics {
        qint64 rssBytes = 0;
        qint64 workingSetBytes = 0;
        qint64 pixmapCacheBytes = 0;
        int pixmapCacheLimitBytes = 0;
        int imageCacheCount = 0;
        qint64 imageCacheBytes = 0;
        double imageCacheHitRate = 0.0;
        int qobjectCount = 0;
        int qwidgetCount = 0;
        int qlayoutCount = 0;
        int activeReplyCount = 0;
        int visibleSongCardCount = 0;
        int paintEventCount = 0;
        int layoutRequestCount = 0;
        qint64 frameTimeUs = 0;
        int slowFrameCount = 0;
        int verySlowFrameCount = 0;
    };

    const Metrics& currentMetrics() const;

public slots:
    void onPaintEvent();
    void onLayoutRequest();
    void onFrameStart();
    void onFrameEnd();

private:
    void collectMetrics();
    void logMetrics();

    ImageLoader* m_imageLoader = nullptr;
    QTimer m_timer;
    QElapsedTimer m_frameTimer;
    Metrics m_metrics;
    int m_intervalSec = 3;
    int m_paintCount = 0;
    int m_layoutCount = 0;
    int m_totalFrames = 0;
    qint64 m_totalFrameTime = 0;
    int m_slowFrameCount = 0;
    int m_verySlowFrameCount = 0;
};