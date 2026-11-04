#include "PlaybackStatsService.h"
#include "utils/Logger.hpp"

#include <QSqlQuery>
#include <QSqlError>
#include <QStandardPaths>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QDateTime>
#include <algorithm>

PlaybackStatsService::PlaybackStatsService(QObject* parent)
    : QObject(parent)
{
    QString connName = QString("playback_stats_%1").arg(reinterpret_cast<quintptr>(this));
    m_db = QSqlDatabase::addDatabase("QSQLITE", connName);
    QString dbPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir(dbPath).mkpath(".");
    m_db.setDatabaseName(dbPath + "/playback_stats.db");
    m_dbOpened = m_db.open();
    if (!m_dbOpened) {
        LOG_WARN("[PlaybackStatsService] failed to open db:" << m_db.lastError().text());
        return;
    }

    // ★ P0: DDL 错误检查
    QSqlQuery q(m_db);
    if (!q.exec("CREATE TABLE IF NOT EXISTS playback_stats ("
           "id INTEGER PRIMARY KEY AUTOINCREMENT,"
           "music_id INTEGER NOT NULL,"
           "event_type TEXT NOT NULL,"
           "duration_ms INTEGER DEFAULT 0,"
           "position_ms INTEGER DEFAULT 0,"
           "value INTEGER DEFAULT 0,"
           "synced INTEGER DEFAULT 0,"
           "created_at INTEGER NOT NULL"
           ")")) {
        LOG_WARN("[PlaybackStatsService] CREATE TABLE failed:" << q.lastError().text());
    }
    if (!q.exec("CREATE INDEX IF NOT EXISTS idx_stats_synced ON playback_stats(synced, created_at)")) {
        LOG_WARN("[PlaybackStatsService] CREATE INDEX failed:" << q.lastError().text());
    }
}

PlaybackStatsService::~PlaybackStatsService()
{
    if (m_dbOpened) m_db.close();
}

void PlaybackStatsService::recordSongStarted(qint64 musicId, qint64 durationMs)
{
    recordEvent(Started, musicId, durationMs, 0, 0);
}

void PlaybackStatsService::recordSongEnded(qint64 musicId, qint64 durationMs, qint64 positionMs)
{
    recordEvent(Ended, musicId, durationMs, positionMs, 0);
}

void PlaybackStatsService::recordSongSkipped(qint64 musicId, qint64 positionMs)
{
    recordEvent(Skipped, musicId, 0, positionMs, 0);
}

void PlaybackStatsService::recordSongLiked(qint64 musicId, bool liked)
{
    recordEvent(Liked, musicId, 0, 0, liked ? 1 : 0);
}

void PlaybackStatsService::recordEvent(EventType type, qint64 musicId,
                                       qint64 durationMs, qint64 positionMs, int value)
{
    if (!m_dbOpened || musicId <= 0) return;
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO playback_stats (music_id, event_type, duration_ms, position_ms, value, created_at)"
              "VALUES (?, ?, ?, ?, ?, ?)");
    q.addBindValue(musicId);
    q.addBindValue(eventTypeString(type));
    q.addBindValue(durationMs);
    q.addBindValue(positionMs);
    q.addBindValue(value);
    q.addBindValue(QDateTime::currentDateTimeUtc().toSecsSinceEpoch());
    if (!q.exec()) {
        LOG_WARN("[PlaybackStatsService] recordEvent failed:" << q.lastError().text());
    }
}

QJsonArray PlaybackStatsService::exportUnsynced(int limit)
{
    QJsonArray arr;
    if (!m_dbOpened) return arr;
    QSqlQuery q(m_db);
    q.prepare("SELECT id, music_id, event_type, duration_ms, position_ms, value, created_at"
              " FROM playback_stats WHERE synced = 0 ORDER BY created_at ASC LIMIT ?");
    q.addBindValue(limit);
    if (!q.exec()) return arr;

    while (q.next()) {
        QJsonObject obj;
        obj["id"] = q.value("id").toLongLong();
        obj["musicId"] = q.value("music_id").toLongLong();
        obj["eventType"] = q.value("event_type").toString();
        obj["durationMs"] = q.value("duration_ms").toLongLong();
        obj["positionMs"] = q.value("position_ms").toLongLong();
        obj["value"] = q.value("value").toInt();
        obj["createdAt"] = q.value("created_at").toLongLong();
        arr.append(obj);
    }
    return arr;
}

void PlaybackStatsService::markSynced(const QList<qint64>& ids)
{
    if (!m_dbOpened || ids.isEmpty()) return;
    // P0: 批量上限 500，防止 SQL 超长
    const int kMaxBatch = 500;
    for (int base = 0; base < ids.size(); base += kMaxBatch) {
        int batchSize = (std::min)(kMaxBatch, static_cast<int>(ids.size() - base));
        QSqlQuery q(m_db);
        QString placeholders;
        for (int i = 0; i < batchSize; ++i) {
            if (i > 0) placeholders += ",";
            placeholders += "?";
        }
        q.prepare(QString("UPDATE playback_stats SET synced = 1 WHERE id IN (%1)").arg(placeholders));
        for (int i = 0; i < batchSize; ++i) q.addBindValue(ids[base + i]);
        // ★ P0: 错误检查
        if (!q.exec()) {
            LOG_WARN("[PlaybackStatsService] markSynced failed:" << q.lastError().text());
        }
    }
}

int PlaybackStatsService::count() const
{
    if (!m_dbOpened) return 0;
    QSqlQuery q(m_db);
    // ★ P0: 错误检查
    if (!q.exec("SELECT COUNT(*) FROM playback_stats")) {
        LOG_WARN("[PlaybackStatsService] count query failed:" << q.lastError().text());
        return 0;
    }
    if (q.next()) return q.value(0).toInt();
    return 0;
}

QString PlaybackStatsService::eventTypeString(EventType t) const
{
    switch (t) {
    case Started: return "started";
    case Ended:   return "ended";
    case Skipped: return "skipped";
    case Liked:   return "liked";
    }
    return "unknown";
}
