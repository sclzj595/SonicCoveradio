#pragma once

#include "SqliteRepository.h"
#include <QJsonObject>
#include <QJsonArray>

class LocalMusicRepository : public SqliteRepository
{
public:
    LocalMusicRepository(QSqlDatabase* db) : SqliteRepository(db) {}

    void insertMusic(const QJsonObject& music);
    void removeMusic(const QString& filePath);
    QJsonArray getAllMusic();
    QJsonArray searchMusic(const QString& keyword, int limit = 30);
    int musicCount();
};
