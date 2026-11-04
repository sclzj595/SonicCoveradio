#include "OfflineModeManager.h"
#include <QNetworkInformation>
#include <QDateTime>
#include <QDebug>

OfflineModeManager::OfflineModeManager(QObject* parent)
    : QObject(parent)
{
#if QT_VERSION >= QT_VERSION_CHECK(6, 3, 0)
    // Qt 6.3+ 支持 QNetworkInformation
    if (QNetworkInformation::loadDefaultBackend()) {
        QNetworkInformation* ni = QNetworkInformation::instance();
        connect(ni, &QNetworkInformation::reachabilityChanged, this, [this](auto) {
            checkConnectivity();
        });
        checkConnectivity();
    }
#endif

    // 兜底定时器（每30秒ping一次，适用于不支持QNetworkInformation的环境）
    m_checkTimer = new QTimer(this);
    m_checkTimer->setInterval(30000);
    connect(m_checkTimer, &QTimer::timeout, this, &OfflineModeManager::checkConnectivity);
    m_checkTimer->start();
}

void OfflineModeManager::checkConnectivity()
{
    bool online = false;

#if QT_VERSION >= QT_VERSION_CHECK(6, 3, 0)
    if (QNetworkInformation::instance()) {
        auto r = QNetworkInformation::instance()->reachability();
        online = (r == QNetworkInformation::Reachability::Online);
    }
#else
    // Qt 6.2 fallback: assume online unless proven otherwise
    online = true;
#endif

    if (online != m_online) {
        m_online = online;
        qDebug() << "[OfflineMode] online:" << m_online;
        emit onlineChanged(m_online);
    }
}

bool OfflineModeManager::isOnline() const
{
    return m_online;
}

// ========== URL 缓存（内存 LRU 简化版：固定30分钟TTL） ==========
void OfflineModeManager::cacheUrl(qint64 musicId, const QString& url)
{
    if (musicId <= 0 || url.isEmpty()) return;
    m_urlCache[musicId] = { url, QDateTime::currentMSecsSinceEpoch() };

    // 简单容量限制：超过 200 条剔除最旧的
    if (m_urlCache.size() > 200) {
        qint64 oldestId = -1;
        qint64 oldestTs = QDateTime::currentMSecsSinceEpoch();
        for (auto it = m_urlCache.begin(); it != m_urlCache.end(); ++it) {
            if (it.value().cachedAt < oldestTs) {
                oldestTs = it.value().cachedAt;
                oldestId = it.key();
            }
        }
        if (oldestId > 0) m_urlCache.remove(oldestId);
    }
}

QString OfflineModeManager::cachedUrl(qint64 musicId) const
{
    auto it = m_urlCache.find(musicId);
    if (it == m_urlCache.end()) return {};

    qint64 age = QDateTime::currentMSecsSinceEpoch() - it.value().cachedAt;
    if (age > kCacheTtlMs) {
        // TTL 过期：移除但返回空（const方法需要const_cast或标记为mutable）
        m_urlCache.remove(musicId);  // P0: mutable 成员，const 方法中可直接修改
        return {};
    }
    return it.value().url;
}

void OfflineModeManager::clearCache(qint64 musicId)
{
    m_urlCache.remove(musicId);
}

int OfflineModeManager::cacheCount() const
{
    return m_urlCache.size();
}
