#pragma once

#include <QObject>
#include <QJsonObject>
#include <QSqlDatabase>

class PlaybackStatsService : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlaybackStatsService)

public:
    enum EventType { Started, Ended, Skipped, Liked };
    Q_ENUM(EventType)

    explicit PlaybackStatsService(QObject* parent = nullptr);
    ~PlaybackStatsService() override;

    void recordSongStarted(qint64 musicId, qint64 durationMs = 0);
    void recordSongEnded(qint64 musicId, qint64 durationMs, qint64 positionMs);
    void recordSongSkipped(qint64 musicId, qint64 positionMs);
    void recordSongLiked(qint64 musicId, bool liked);

    QJsonArray exportUnsynced(int limit = 100);

    void markSynced(const QList<qint64>& ids);

    int count() const;

private:
    void recordEvent(EventType type, qint64 musicId,
                     qint64 durationMs = 0, qint64 positionMs = 0, int value = 0);
    QString eventTypeString(EventType t) const;

    QSqlDatabase m_db;
    bool m_dbOpened = false;
};
