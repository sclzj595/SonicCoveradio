#include "LyricCache.h"
#include "utils/Logger.hpp"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCryptographicHash>

LyricCache::LyricCache(QObject* parent) : QObject(parent)
{
    QDir cacheDir(QDir::homePath() + "/.soniccoveradio/cache");
    if (!cacheDir.exists()) {
        cacheDir.mkpath(".");
    }
    m_dbPath = cacheDir.absoluteFilePath("lyrics.json");
}

LyricCache::~LyricCache() = default;

void LyricCache::setMaxMemorySize(int bytes)
{
    QMutexLocker lock(&m_mutex);
    m_maxMemorySize = bytes;
}

void LyricCache::setCacheTTL(int seconds)
{
    QMutexLocker lock(&m_mutex);
    m_cacheTTL = seconds;
}

QString LyricCache::loadFromDisk(const QString& key) const
{
    QFile file(m_dbPath);
    if (!file.exists()) return QString();

    if (!file.open(QIODevice::ReadOnly)) {
        LOG_WARN("[LyricCache] Failed to open lyric cache file");
        return QString();
    }

    QByteArray data = file.readAll();
    file.close();

    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError) {
        LOG_WARN("[LyricCache] Failed to parse lyric cache: " << error.errorString());
        return QString();
    }

    QJsonObject obj = doc.object();
    if (!obj.contains(key)) return QString();

    QJsonObject entry = obj[key].toObject();
    qint64 timestamp = entry["timestamp"].toVariant().toLongLong();
    if (m_cacheTTL > 0 && (QDateTime::currentSecsSinceEpoch() - timestamp) > m_cacheTTL) {
        return QString();
    }

    return entry["lrc"].toString();
}

void LyricCache::saveToDisk(const QString& key, const QString& lrc)
{
    QFile file(m_dbPath);
    QJsonObject obj;

    if (file.exists()) {
        if (file.open(QIODevice::ReadOnly)) {
            QJsonParseError error;
            QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
            if (error.error == QJsonParseError::NoError) {
                obj = doc.object();
            }
            file.close();
        }
    }

    QJsonObject entry;
    entry["lrc"] = lrc;
    entry["timestamp"] = QDateTime::currentSecsSinceEpoch();
    obj[key] = entry;

    if (obj.size() > 1000) {
        QStringList keys = obj.keys();
        std::sort(keys.begin(), keys.end(), [&](const QString& a, const QString& b) {
            return obj[a].toObject()["timestamp"].toVariant().toLongLong()
                 < obj[b].toObject()["timestamp"].toVariant().toLongLong();
        });
        for (int i = 0; i < keys.size() - 500; ++i) {
            obj.remove(keys[i]);
        }
    }

    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        file.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
        file.close();
    }
}

void LyricCache::evictOldest()
{
    if (m_lruOrder.isEmpty()) return;

    QString oldestKey = m_lruOrder.takeFirst();
    m_memoryCache.remove(oldestKey);
}

void LyricCache::pruneExpired()
{
    qint64 now = QDateTime::currentSecsSinceEpoch();
    QList<QString> toRemove;

    for (auto it = m_memoryCache.begin(); it != m_memoryCache.end(); ++it) {
        if (m_cacheTTL > 0 && (now - it.value().timestamp) > m_cacheTTL) {
            toRemove.append(it.key());
        }
    }

    for (const QString& key : toRemove) {
        m_memoryCache.remove(key);
        m_lruOrder.removeOne(key);
    }
}

bool LyricCache::hasLyric(const QString& key) const
{
    QMutexLocker lock(&m_mutex);
    if (m_memoryCache.contains(key)) {
        return true;
    }
    return !loadFromDisk(key).isEmpty();
}

QString LyricCache::getLyricSync(const QString& key) const
{
    QMutexLocker lock(&m_mutex);
    if (m_memoryCache.contains(key)) {
        return m_memoryCache[key].lrc;
    }
    return loadFromDisk(key);
}

void LyricCache::getLyric(const QString& key, std::function<void(const QString&)> callback)
{
    QMutexLocker lock(&m_mutex);

    pruneExpired();

    if (m_memoryCache.contains(key)) {
        QString lrc = m_memoryCache[key].lrc;
        m_memoryCache[key].accessCount++;
        m_lruOrder.removeOne(key);
        m_lruOrder.append(key);
        lock.unlock();
        callback(lrc);
        return;
    }

    QString diskLrc = loadFromDisk(key);
    if (!diskLrc.isEmpty()) {
        CacheEntry entry;
        entry.lrc = diskLrc;
        entry.timestamp = QDateTime::currentSecsSinceEpoch();
        entry.accessCount = 1;
        m_memoryCache[key] = entry;
        m_lruOrder.append(key);

        while (m_memoryCache.size() > 100) {
            evictOldest();
        }

        lock.unlock();
        callback(diskLrc);
        return;
    }

    if (!m_pendingRequests.contains(key)) {
        m_pendingRequests[key] = PendingRequest();
    }
    m_pendingRequests[key].callbacks.push_back(callback);
}

void LyricCache::putLyric(const QString& key, const QString& lrc)
{
    QMutexLocker lock(&m_mutex);

    if (lrc.isEmpty()) {
        m_memoryCache.remove(key);
        m_lruOrder.removeOne(key);
        m_pendingRequests.remove(key);
        return;
    }

    CacheEntry entry;
    entry.lrc = lrc;
    entry.timestamp = QDateTime::currentSecsSinceEpoch();
    entry.accessCount = 1;
    m_memoryCache[key] = entry;

    m_lruOrder.removeOne(key);
    m_lruOrder.append(key);

    while (m_memoryCache.size() > 100) {
        evictOldest();
    }

    saveToDisk(key, lrc);

    if (m_pendingRequests.contains(key)) {
        auto& pending = m_pendingRequests[key];
        pending.inFlight = false;
        for (const auto& cb : pending.callbacks) {
            cb(lrc);
        }
        m_pendingRequests.remove(key);
    }
}

void LyricCache::clear()
{
    QMutexLocker lock(&m_mutex);
    m_memoryCache.clear();
    m_lruOrder.clear();
    m_pendingRequests.clear();
    QFile::remove(m_dbPath);
}
