#include "LocalCache.h"
#include "repository/PlayHistoryRepository.h"
#include "repository/SearchHistoryRepository.h"
#include "repository/PlayStateRepository.h"
#include "repository/MusicCacheRepository.h"
#include "repository/CookieRepository.h"
#include "repository/LocalMusicRepository.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QStandardPaths>
#include <QDir>
#include <QDateTime>
#include <QJsonDocument>
#include <QDebug>
#include <QRegularExpression>

LocalCache::LocalCache(QObject* parent)
    : QObject(parent)
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(path);
    m_db = QSqlDatabase::addDatabase("QSQLITE", "local_cache");
    m_db.setDatabaseName(path + "/soniccoveradio.db");
    m_db.open();
    initTables();

    m_playHistoryRepo = std::make_unique<PlayHistoryRepository>(&m_db);
    m_searchHistoryRepo = std::make_unique<SearchHistoryRepository>(&m_db);
    m_playStateRepo = std::make_unique<PlayStateRepository>(&m_db);
    m_musicCacheRepo = std::make_unique<MusicCacheRepository>(&m_db);
    m_cookieRepo = std::make_unique<CookieRepository>(&m_db);
    m_localMusicRepo = std::make_unique<LocalMusicRepository>(&m_db);
}

LocalCache::~LocalCache() = default;

void LocalCache::initTables()
{
    QSqlQuery q(m_db);
    q.exec("CREATE TABLE IF NOT EXISTS kv_store (key TEXT PRIMARY KEY, value TEXT)");
    q.exec("CREATE TABLE IF NOT EXISTS play_history ("
           "id INTEGER PRIMARY KEY AUTOINCREMENT, "
           "music_id INTEGER, "
           "play_time TEXT, "
           "music_data TEXT)");
    q.exec("CREATE TABLE IF NOT EXISTS search_history ("
           "keyword TEXT NOT NULL, "
           "searched_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP)");
    q.exec("CREATE TABLE IF NOT EXISTS music_cache ("
           "music_id INTEGER PRIMARY KEY, "
           "source TEXT, "
           "source_id TEXT, "
           "name TEXT, "
           "artist TEXT, "
           "album TEXT, "
           "cover TEXT, "
           "duration INTEGER, "
           "fee INTEGER, "
           "created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP)");
    q.exec("CREATE INDEX IF NOT EXISTS idx_music_cache_name ON music_cache(name)");
    q.exec("CREATE INDEX IF NOT EXISTS idx_music_cache_artist ON music_cache(artist)");
    q.exec("CREATE INDEX IF NOT EXISTS idx_music_cache_album ON music_cache(album)");
    q.exec("DELETE FROM music_cache WHERE name IS NULL OR name = ''");

    q.exec("CREATE TABLE IF NOT EXISTS local_music ("
           "file_path TEXT PRIMARY KEY, "
           "file_name TEXT, "
           "name TEXT, "
           "artist TEXT, "
           "album TEXT, "
           "duration INTEGER DEFAULT 0, "
           "file_size INTEGER DEFAULT 0, "
           "format TEXT, "
           "modified_at INTEGER, "
           "indexed_at INTEGER)");
    q.exec("CREATE INDEX IF NOT EXISTS idx_local_music_name ON local_music(name)");
    q.exec("CREATE INDEX IF NOT EXISTS idx_local_music_artist ON local_music(artist)");
}

void LocalCache::setValue(const QString& key, const QString& value)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(m_db);
    q.prepare("INSERT OR REPLACE INTO kv_store (key, value) VALUES (?, ?)");
    q.addBindValue(key);
    q.addBindValue(value);
    q.exec();
}

QString LocalCache::getValue(const QString& key, const QString& defaultValue)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(m_db);
    q.prepare("SELECT value FROM kv_store WHERE key = ?");
    q.addBindValue(key);
    if (q.exec() && q.next()) return q.value(0).toString();
    return defaultValue;
}

void LocalCache::savePlayHistory(const QJsonObject& song)
{
    m_playHistoryRepo->savePlayHistory(song);
    emit historyUpdated();
}

QJsonArray LocalCache::getRecentHistory(int limit)
{
    return m_playHistoryRepo->getRecentHistory(limit);
}

void LocalCache::savePlayState(const QJsonObject& song, int queueIndex, qint64 positionMs, int playMode)
{
    m_playStateRepo->savePlayState(song, queueIndex, positionMs, playMode);
}

QJsonObject LocalCache::loadPlayState()
{
    return m_playStateRepo->loadPlayState();
}

void LocalCache::saveSearchHistory(const QString& keyword)
{
    m_searchHistoryRepo->saveSearchHistory(keyword);
}

QStringList LocalCache::getSearchHistory(int limit)
{
    return m_searchHistoryRepo->getSearchHistory(limit);
}

void LocalCache::clearSearchHistory()
{
    m_searchHistoryRepo->clearSearchHistory();
}

void LocalCache::saveCookie(const QString& key, const QString& value)
{
    m_cookieRepo->saveCookie(key, value);
}

QString LocalCache::loadCookie(const QString& key)
{
    return m_cookieRepo->loadCookie(key);
}

void LocalCache::saveMusicCacheBatch(const QJsonArray& songs)
{
    m_musicCacheRepo->saveMusicCacheBatch(songs);
}

QJsonArray LocalCache::searchMusicCache(const QString& keyword, int limit)
{
    return m_musicCacheRepo->searchMusicCache(keyword, limit);
}

QJsonArray LocalCache::getAllMusicCache()
{
    return m_musicCacheRepo->getAllMusicCache();
}

int LocalCache::musicCacheCount()
{
    return m_musicCacheRepo->musicCacheCount();
}

PlayHistoryRepository* LocalCache::playHistoryRepository() const
{
    return m_playHistoryRepo.get();
}

SearchHistoryRepository* LocalCache::searchHistoryRepository() const
{
    return m_searchHistoryRepo.get();
}

PlayStateRepository* LocalCache::playStateRepository() const
{
    return m_playStateRepo.get();
}

MusicCacheRepository* LocalCache::musicCacheRepository() const
{
    return m_musicCacheRepo.get();
}

CookieRepository* LocalCache::cookieRepository() const
{
    return m_cookieRepo.get();
}

LocalMusicRepository* LocalCache::localMusicRepository() const
{
    return m_localMusicRepo.get();
}
