#pragma once

#include "SqliteRepository.h"
#include <QJsonObject>

class PlayStateRepository : public SqliteRepository
{
public:
    PlayStateRepository(QSqlDatabase* db) : SqliteRepository(db) {}

    void savePlayState(const QJsonObject& song, int queueIndex, qint64 positionMs, int playMode);
    QJsonObject loadPlayState();
};
