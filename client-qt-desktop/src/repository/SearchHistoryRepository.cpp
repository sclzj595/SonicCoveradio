#include "SearchHistoryRepository.h"
#include <QSqlQuery>
#include <QMutexLocker>

void SearchHistoryRepository::saveSearchHistory(const QString& keyword)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    if (keyword.trimmed().isEmpty()) return;
    QSqlQuery q(*m_db);
    q.prepare("INSERT INTO search_history (keyword) VALUES (?)");
    q.addBindValue(keyword.trimmed());
    execQuery(q);
    q.exec("DELETE FROM search_history WHERE rowid NOT IN (SELECT rowid FROM search_history ORDER BY rowid DESC LIMIT 50)");
}

QStringList SearchHistoryRepository::getSearchHistory(int limit)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QStringList list;
    QSqlQuery q(*m_db);
    q.prepare("SELECT DISTINCT keyword FROM search_history ORDER BY rowid DESC LIMIT ?");
    q.addBindValue(limit);
    if (!execQuery(q)) return list;
    while (q.next()) list.append(q.value(0).toString());
    return list;
}

void SearchHistoryRepository::clearSearchHistory()
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(*m_db);
    q.exec("DELETE FROM search_history");
}
