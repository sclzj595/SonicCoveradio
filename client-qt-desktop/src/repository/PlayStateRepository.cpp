#include "PlayStateRepository.h"
#include <QSqlQuery>
#include <QJsonDocument>
#include <QMutexLocker>
#include <QDateTime>

void PlayStateRepository::savePlayState(const QJsonObject& song, int queueIndex, qint64 positionMs, int playMode)
{
    QJsonObject state;
    state["song"] = song;
    state["queueIndex"] = queueIndex;
    state["positionMs"] = positionMs;
    state["playMode"] = playMode;
    state["savedAt"] = QDateTime::currentDateTimeUtc().toMSecsSinceEpoch();
    
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(*m_db);
    q.prepare("INSERT OR REPLACE INTO kv_store (key, value) VALUES (?, ?)");
    q.addBindValue("play_state");
    q.addBindValue(QJsonDocument(state).toJson(QJsonDocument::Compact));
    execQuery(q);
}

QJsonObject PlayStateRepository::loadPlayState()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(*m_db);
    q.prepare("SELECT value FROM kv_store WHERE key = ?");
    q.addBindValue("play_state");
    if (!execQuery(q) || !q.next()) return {};
    
    QString raw = q.value(0).toString();
    if (raw.isEmpty()) return {};
    QJsonDocument doc = QJsonDocument::fromJson(raw.toUtf8());
    if (!doc.isObject()) return {};
    
    QJsonObject state = doc.object();
    qint64 savedAt = state["savedAt"].toVariant().toLongLong();
    if (QDateTime::currentMSecsSinceEpoch() - savedAt > 86400000)
        return {};
    return state;
}
