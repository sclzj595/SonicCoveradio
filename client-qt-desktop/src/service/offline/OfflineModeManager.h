#pragma once

#include <QObject>
#include <QMap>
#include <QString>
#include <QTimer>

class OfflineModeManager : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(OfflineModeManager)

public:
    explicit OfflineModeManager(QObject* parent = nullptr);

    bool isOnline() const;

    void cacheUrl(qint64 musicId, const QString& url);
    QString cachedUrl(qint64 musicId) const;
    void clearCache(qint64 musicId);
    int cacheCount() const;

signals:
    void onlineChanged(bool online);
    void cacheCleared();

private:
    void checkConnectivity();

    struct CacheEntry {
        QString url;
        qint64  cachedAt;
    };
    static constexpr qint64 kCacheTtlMs = 30 * 60 * 1000;

    mutable QMap<qint64, CacheEntry> m_urlCache;
    QTimer* m_checkTimer;
    bool m_online = true;
};
