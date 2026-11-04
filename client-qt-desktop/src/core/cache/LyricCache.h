#pragma once

#include <QObject>
#include <QString>
#include <QHash>
#include <QList>
#include <QMutex>
#include <functional>

class LyricCache : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LyricCache)

public:
    explicit LyricCache(QObject* parent = nullptr);
    ~LyricCache() override;

    void getLyric(const QString& key, std::function<void(const QString&)> callback);

    void putLyric(const QString& key, const QString& lrc);

    bool hasLyric(const QString& key) const;

    QString getLyricSync(const QString& key) const;

    void clear();

    void setMaxMemorySize(int bytes);

    void setCacheTTL(int seconds);

private:
    QString loadFromDisk(const QString& key) const;
    void saveToDisk(const QString& key, const QString& lrc);
    void pruneExpired();
    void evictOldest();

    struct CacheEntry {
        QString lrc;
        qint64 timestamp;
        int accessCount;
    };

    struct PendingRequest {
        std::vector<std::function<void(const QString&)>> callbacks;
        bool inFlight = false;
    };

    mutable QMutex m_mutex;
    QHash<QString, CacheEntry> m_memoryCache;
    QHash<QString, PendingRequest> m_pendingRequests;
    QList<QString> m_lruOrder;

    int m_maxMemorySize = 2 * 1024 * 1024;
    int m_cacheTTL = 3600 * 24;

    QString m_dbPath;
};
