#pragma once

#include "SqliteRepository.h"
#include <QJsonObject>
#include <QJsonArray>

class MusicCacheRepository : public SqliteRepository
{
public:
    MusicCacheRepository(QSqlDatabase* db) : SqliteRepository(db) {}

    void saveMusicCacheBatch(const QJsonArray& songs);
    QJsonArray searchMusicCache(const QString& keyword, int limit = 30);
    QJsonArray getAllMusicCache();
    int musicCacheCount();
};
