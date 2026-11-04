#pragma once

#include <QObject>
#include <QSqlDatabase>
#include <QJsonObject>
#include <QJsonArray>
#include <QStringList>
#include <QMutex>

class PlayHistoryRepository;
class SearchHistoryRepository;
class PlayStateRepository;
class MusicCacheRepository;
class CookieRepository;
class LocalMusicRepository;

class LocalCache : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LocalCache)

public:
    explicit LocalCache(QObject* parent = nullptr);
    ~LocalCache() override;

    void setValue(const QString& key, const QString& value);
    QString getValue(const QString& key, const QString& defaultValue = "");

    void savePlayHistory(const QJsonObject& song);
    QJsonArray getRecentHistory(int limit = 20);

signals:
    void historyUpdated();

public:
    void savePlayState(const QJsonObject& song, int queueIndex, qint64 positionMs, int playMode);
    QJsonObject loadPlayState();

    void saveSearchHistory(const QString& keyword);
    QStringList getSearchHistory(int limit = 10);
    void clearSearchHistory();

    void saveCookie(const QString& key, const QString& value);
    QString loadCookie(const QString& key);

    void saveMusicCacheBatch(const QJsonArray& songs);
    QJsonArray searchMusicCache(const QString& keyword, int limit = 30);
    QJsonArray getAllMusicCache();
    int musicCacheCount();

    PlayHistoryRepository* playHistoryRepository() const;
    SearchHistoryRepository* searchHistoryRepository() const;
    PlayStateRepository* playStateRepository() const;
    MusicCacheRepository* musicCacheRepository() const;
    CookieRepository* cookieRepository() const;
    LocalMusicRepository* localMusicRepository() const;

private:
    void initTables();

    QSqlDatabase m_db;
    mutable QMutex m_mutex;

    std::unique_ptr<PlayHistoryRepository> m_playHistoryRepo;
    std::unique_ptr<SearchHistoryRepository> m_searchHistoryRepo;
    std::unique_ptr<PlayStateRepository> m_playStateRepo;
    std::unique_ptr<MusicCacheRepository> m_musicCacheRepo;
    std::unique_ptr<CookieRepository> m_cookieRepo;
    std::unique_ptr<LocalMusicRepository> m_localMusicRepo;
};
