#pragma once

#include <QObject>
#include <QSqlDatabase>
#include <QMutex>
#include <QJsonObject>
#include <QJsonArray>

class SqliteRepository
{
public:
    SqliteRepository(QSqlDatabase* db) : m_db(db) {}
    virtual ~SqliteRepository() = default;

    SqliteRepository(const SqliteRepository&) = delete;
    SqliteRepository& operator=(const SqliteRepository&) = delete;

protected:
    bool execQuery(QSqlQuery& q) const;

    QSqlDatabase* m_db;
    mutable QMutex m_mutex;
};
