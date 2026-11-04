#pragma once

#include <QObject>
#include <QJsonObject>

class NetworkService;
class PlaybackStatsService;

class PlayHistoryReporter : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlayHistoryReporter)

public:
    explicit PlayHistoryReporter(NetworkService* net, PlaybackStatsService* stats, QObject* parent = nullptr);

    void recordPlayHistory(qint64 musicId);
    void recordSongStarted(qint64 musicId, qint64 durationMs);
    void recordSongEnded(qint64 musicId, qint64 durationMs, qint64 positionMs);
    void recordSongSkipped(qint64 musicId, qint64 positionMs);

private:
    NetworkService* m_net = nullptr;
    PlaybackStatsService* m_stats = nullptr;
};
