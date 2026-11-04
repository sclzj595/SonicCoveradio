#include "MusicCacheRepository.h"
#include <QSqlQuery>
#include <QMutexLocker>
#include <QJsonDocument>

void MusicCacheRepository::saveMusicCacheBatch(const QJsonArray& songs)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(*m_db);
    q.exec("BEGIN TRANSACTION");
    for (const QJsonValue& v : songs) {
        QJsonObject s = v.toObject();
        if (s.isEmpty()) continue;

        qint64 mid = s["musicId"].toVariant().toLongLong();
        if (mid == 0 && s["source"].toString() == "netease" && !s["sourceId"].toString().isEmpty()) {
            mid = s["sourceId"].toString().toLongLong();
        }
        if (mid == 0) continue;

        q.prepare("INSERT OR REPLACE INTO music_cache "
                  "(music_id, source, source_id, name, artist, album, cover, duration, fee) "
                  "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
        q.addBindValue(mid);
        q.addBindValue(s["source"].toString(""));
        q.addBindValue(s["sourceId"].toString(""));
        q.addBindValue(s["name"].toString(""));
        q.addBindValue(s["artist"].toString(""));
        q.addBindValue(s["album"].toString(""));
        q.addBindValue(s["cover"].toString(""));
        q.addBindValue(s["duration"].toInt());
        q.addBindValue(s["fee"].toInt());
        execQuery(q);
    }
    q.exec("COMMIT");
    q.exec("DELETE FROM music_cache WHERE music_id NOT IN "
           "(SELECT music_id FROM music_cache ORDER BY created_at DESC LIMIT 2000)");
}

QJsonArray MusicCacheRepository::searchMusicCache(const QString& keyword, int limit)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QJsonArray arr;
    if (keyword.trimmed().isEmpty()) return arr;

    QString like = "%" + keyword.trimmed() + "%";
    QSqlQuery q(*m_db);
    q.prepare("SELECT music_id, source, source_id, name, artist, album, cover, duration, fee "
              "FROM music_cache WHERE name LIKE ? OR artist LIKE ? OR album LIKE ? LIMIT ?");
    q.addBindValue(like);
    q.addBindValue(like);
    q.addBindValue(like);
    q.addBindValue(limit);
    if (!execQuery(q)) return arr;

    while (q.next()) {
        QJsonObject s;
        s["musicId"]  = q.value(0).toLongLong();
        s["source"]   = q.value(1).toString();
        s["sourceId"] = q.value(2).toString();
        s["name"]     = q.value(3).toString();
        s["artist"]   = q.value(4).toString();
        s["album"]    = q.value(5).toString();
        s["cover"]    = q.value(6).toString();
        s["duration"] = q.value(7).toInt();
        s["fee"]      = q.value(8).toInt();
        arr.append(s);
    }
    return arr;
}

QJsonArray MusicCacheRepository::getAllMusicCache()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QJsonArray arr;
    QSqlQuery q(*m_db);
    q.exec("SELECT music_id, source, source_id, name, artist, album, cover, duration, fee FROM music_cache");
    while (q.next()) {
        QJsonObject s;
        s["musicId"]  = q.value(0).toLongLong();
        s["source"]   = q.value(1).toString();
        s["sourceId"] = q.value(2).toString();
        s["name"]     = q.value(3).toString();
        s["artist"]   = q.value(4).toString();
        s["album"]    = q.value(5).toString();
        s["cover"]    = q.value(6).toString();
        s["duration"] = q.value(7).toInt();
        s["fee"]      = q.value(8).toInt();
        arr.append(s);
    }
    return arr;
}

int MusicCacheRepository::musicCacheCount()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(*m_db);
    q.exec("SELECT COUNT(*) FROM music_cache");
    if (q.next()) return q.value(0).toInt();
    return 0;
}
