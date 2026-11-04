#include "LocalMusicRepository.h"
#include <QSqlQuery>
#include <QMutexLocker>

void LocalMusicRepository::insertMusic(const QJsonObject& music)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(*m_db);
    q.prepare("INSERT OR REPLACE INTO local_music "
              "(file_path, file_name, name, artist, album, duration, file_size, format, modified_at, indexed_at) "
              "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)");
    q.addBindValue(music["filePath"].toString());
    q.addBindValue(music["fileName"].toString());
    q.addBindValue(music["name"].toString());
    q.addBindValue(music["artist"].toString());
    q.addBindValue(music["album"].toString());
    q.addBindValue(music["duration"].toInt());
    q.addBindValue(music["fileSize"].toVariant().toLongLong());
    q.addBindValue(music["format"].toString());
    q.addBindValue(music["modifiedAt"].toVariant().toLongLong());
    q.addBindValue(music["indexedAt"].toVariant().toLongLong());
    execQuery(q);
}

void LocalMusicRepository::removeMusic(const QString& filePath)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(*m_db);
    q.prepare("DELETE FROM local_music WHERE file_path = ?");
    q.addBindValue(filePath);
    execQuery(q);
}

QJsonArray LocalMusicRepository::getAllMusic()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QJsonArray arr;
    QSqlQuery q(*m_db);
    q.exec("SELECT file_path, file_name, name, artist, album, duration, file_size, format, modified_at, indexed_at FROM local_music");
    while (q.next()) {
        QJsonObject m;
        m["filePath"]   = q.value(0).toString();
        m["fileName"]   = q.value(1).toString();
        m["name"]       = q.value(2).toString();
        m["artist"]     = q.value(3).toString();
        m["album"]      = q.value(4).toString();
        m["duration"]   = q.value(5).toInt();
        m["fileSize"]   = q.value(6).toLongLong();
        m["format"]     = q.value(7).toString();
        m["modifiedAt"] = q.value(8).toLongLong();
        m["indexedAt"]  = q.value(9).toLongLong();
        arr.append(m);
    }
    return arr;
}

QJsonArray LocalMusicRepository::searchMusic(const QString& keyword, int limit)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QJsonArray arr;
    if (keyword.trimmed().isEmpty()) return arr;

    QString like = "%" + keyword.trimmed() + "%";
    QSqlQuery q(*m_db);
    q.prepare("SELECT file_path, file_name, name, artist, album, duration, file_size, format, modified_at, indexed_at "
              "FROM local_music WHERE name LIKE ? OR artist LIKE ? OR album LIKE ? LIMIT ?");
    q.addBindValue(like);
    q.addBindValue(like);
    q.addBindValue(like);
    q.addBindValue(limit);
    if (!execQuery(q)) return arr;

    while (q.next()) {
        QJsonObject m;
        m["filePath"]   = q.value(0).toString();
        m["fileName"]   = q.value(1).toString();
        m["name"]       = q.value(2).toString();
        m["artist"]     = q.value(3).toString();
        m["album"]      = q.value(4).toString();
        m["duration"]   = q.value(5).toInt();
        m["fileSize"]   = q.value(6).toLongLong();
        m["format"]     = q.value(7).toString();
        m["modifiedAt"] = q.value(8).toLongLong();
        m["indexedAt"]  = q.value(9).toLongLong();
        arr.append(m);
    }
    return arr;
}

int LocalMusicRepository::musicCount()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(*m_db);
    q.exec("SELECT COUNT(*) FROM local_music");
    if (q.next()) return q.value(0).toInt();
    return 0;
}
