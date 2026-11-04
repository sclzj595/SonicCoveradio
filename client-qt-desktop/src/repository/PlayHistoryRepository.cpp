#include "PlayHistoryRepository.h"
#include <QSqlQuery>
#include <QJsonDocument>
#include <QMutexLocker>

void PlayHistoryRepository::savePlayHistory(const QJsonObject& song)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(*m_db);
    q.prepare("INSERT INTO play_history (music_id, play_time, music_data) VALUES (?, datetime('now'), ?)");
    q.addBindValue(song["musicId"].toVariant().toLongLong());
    q.addBindValue(QJsonDocument(song).toJson(QJsonDocument::Compact));
    execQuery(q);
}

QJsonArray PlayHistoryRepository::getRecentHistory(int limit)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QJsonArray arr;
    QSqlQuery q(*m_db);
    q.prepare("SELECT music_data FROM play_history ORDER BY id DESC LIMIT ?");
    q.addBindValue(limit);
    if (!execQuery(q)) return arr;
    while (q.next()) {
        QJsonDocument doc = QJsonDocument::fromJson(q.value(0).toByteArray());
        if (doc.isObject()) arr.append(doc.object());
    }
    return arr;
}
