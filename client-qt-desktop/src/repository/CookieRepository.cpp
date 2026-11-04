#include "CookieRepository.h"
#include <QSqlQuery>
#include <QMutexLocker>

void CookieRepository::saveCookie(const QString& key, const QString& value)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(*m_db);
    q.prepare("INSERT OR REPLACE INTO kv_store (key, value) VALUES (?, ?)");
    q.addBindValue("cookie_" + key);
    q.addBindValue(value);
    execQuery(q);
}

QString CookieRepository::loadCookie(const QString& key)
{
    QMutexLocker<QMutex> lock(&m_mutex);
    QSqlQuery q(*m_db);
    q.prepare("SELECT value FROM kv_store WHERE key = ?");
    q.addBindValue("cookie_" + key);
    if (execQuery(q) && q.next()) return q.value(0).toString();
    return QString();
}
