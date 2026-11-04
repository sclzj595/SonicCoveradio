#pragma once

#include "SqliteRepository.h"
#include <QJsonObject>
#include <QJsonArray>

class PlayHistoryRepository : public SqliteRepository
{
public:
    PlayHistoryRepository(QSqlDatabase* db) : SqliteRepository(db) {}

    void savePlayHistory(const QJsonObject& song);
    QJsonArray getRecentHistory(int limit = 20);
};
