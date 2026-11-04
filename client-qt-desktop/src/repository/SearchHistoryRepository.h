#pragma once

#include "SqliteRepository.h"
#include <QString>
#include <QStringList>

class SearchHistoryRepository : public SqliteRepository
{
public:
    SearchHistoryRepository(QSqlDatabase* db) : SqliteRepository(db) {}

    void saveSearchHistory(const QString& keyword);
    QStringList getSearchHistory(int limit = 10);
    void clearSearchHistory();
};
