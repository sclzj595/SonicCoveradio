#include "MemoryMonitor.h"
#include "utils/Logger.hpp"
#include "core/image/ImageLoader.h"
#include <QPixmapCache>
#include <QString>

#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#endif

MemoryMonitor::MemoryMonitor(ImageLoader* imageLoader, QObject* parent)
    : QObject(parent)
    , m_imageLoader(imageLoader)
{
    connect(&m_timer, &QTimer::timeout, this, &MemoryMonitor::collectMetrics);
}

void MemoryMonitor::start()
{
    m_timer.start(m_intervalSec * 1000);
    LOG_INFO("[MemoryMonitor]" << "started, interval=" << m_intervalSec << "s");
}

void MemoryMonitor::stop()
{
    m_timer.stop();
    LOG_INFO("[MemoryMonitor]" << "stopped");
}

void MemoryMonitor::setInterval(int seconds)
{
    m_intervalSec = seconds;
    if (m_timer.isActive()) {
        m_timer.setInterval(seconds * 1000);
    }
}

const MemoryMonitor::Metrics& MemoryMonitor::currentMetrics() const
{
    return m_metrics;
}

void MemoryMonitor::onPaintEvent()
{
    m_paintCount++;
}

void MemoryMonitor::onLayoutRequest()
{
    m_layoutCount++;
}

void MemoryMonitor::onFrameStart()
{
    m_frameTimer.restart();
}

void MemoryMonitor::onFrameEnd()
{
    qint64 elapsed = m_frameTimer.elapsed();
    m_totalFrames++;
    m_totalFrameTime += elapsed;

    if (elapsed > 33) {
        m_verySlowFrameCount++;
    } else if (elapsed > 16) {
        m_slowFrameCount++;
    }
}

void MemoryMonitor::collectMetrics()
{
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        m_metrics.rssBytes = pmc.PagefileUsage;
        m_metrics.workingSetBytes = pmc.WorkingSetSize;
    }
#endif

    m_metrics.pixmapCacheLimitBytes = QPixmapCache::cacheLimit();

    if (m_imageLoader) {
        m_metrics.imageCacheCount = m_imageLoader->cacheCount();
        m_metrics.imageCacheBytes = m_imageLoader->cacheBytes();
        m_metrics.imageCacheHitRate = m_imageLoader->cacheHitRate();
    }

    m_metrics.paintEventCount = m_paintCount;
    m_metrics.layoutRequestCount = m_layoutCount;

    if (m_totalFrames > 0) {
        m_metrics.frameTimeUs = m_totalFrameTime * 1000 / m_totalFrames;
    }
    m_metrics.slowFrameCount = m_slowFrameCount;
    m_metrics.verySlowFrameCount = m_verySlowFrameCount;

    logMetrics();

    m_paintCount = 0;
    m_layoutCount = 0;
    m_totalFrames = 0;
    m_totalFrameTime = 0;
    m_slowFrameCount = 0;
    m_verySlowFrameCount = 0;
}

void MemoryMonitor::logMetrics()
{
    LOG_INFO("[MemoryMonitor] "
             << "RSS=" << m_metrics.rssBytes / (1024 * 1024) << "MB "
             << "WS=" << m_metrics.workingSetBytes / (1024 * 1024) << "MB "
             << "PixmapCache=" << m_metrics.pixmapCacheLimitBytes / 1024 << "KB "
             << "ImageCache=" << m_metrics.imageCacheBytes / (1024 * 1024) << "MB(" << m_metrics.imageCacheCount << ") "
             << "HitRate=" << QString::number(m_metrics.imageCacheHitRate * 100, 'f', 1) << "% "
             << "Paint=" << m_metrics.paintEventCount << " "
             << "Layout=" << m_metrics.layoutRequestCount << " "
             << "Frame=" << m_metrics.frameTimeUs << "us "
             << "Slow=" << m_metrics.slowFrameCount << "/" << m_metrics.verySlowFrameCount);
}
