#pragma once

#include "SqliteRepository.h"
#include <QString>

class CookieRepository : public SqliteRepository
{
public:
    CookieRepository(QSqlDatabase* db) : SqliteRepository(db) {}

    void saveCookie(const QString& key, const QString& value);
    QString loadCookie(const QString& key);
};
