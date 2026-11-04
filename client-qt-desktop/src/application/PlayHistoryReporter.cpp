#include "PlayHistoryReporter.h"
#include "core/network/NetworkService.h"
#include "service/analytics/PlaybackStatsService.h"
#include "utils/Logger.hpp"

PlayHistoryReporter::PlayHistoryReporter(NetworkService* net, PlaybackStatsService* stats, QObject* parent)
    : QObject(parent)
    , m_net(net)
    , m_stats(stats)
{
}

void PlayHistoryReporter::recordPlayHistory(qint64 musicId)
{
    if (!m_net || !m_net->isLoggedIn()) return;

    QJsonObject body;
    body["musicId"] = musicId;

    static quint64 historyReqCounter = 1;
    NetRequest req = NetRequest::makePost(historyReqCounter++, "/history/add", body, "history");
    req.timeoutMs = 8000;

    quint64 reqId = m_net->send(req);

    auto conn = std::make_shared<QMetaObject::Connection>();
    *conn = connect(m_net, &NetworkService::responseReceived, this,
        [this, conn, reqId, musicId](quint64 receivedId, const NetResponse& resp) {
            if (receivedId != reqId) return;
            QObject::disconnect(*conn);

            if (!resp.isHttpOk()) {
                LOG_WARN("[PlayHistoryReporter] recordPlayHistory failed, musicId=" << musicId
                         << " http=" << resp.httpStatusCode);
            } else {
                LOG_DEBUG("[PlayHistoryReporter] recordPlayHistory success, musicId=" << musicId);
            }
        });
}

void PlayHistoryReporter::recordSongStarted(qint64 musicId, qint64 durationMs)
{
    if (m_stats) m_stats->recordSongStarted(musicId, durationMs);
}

void PlayHistoryReporter::recordSongEnded(qint64 musicId, qint64 durationMs, qint64 positionMs)
{
    if (m_stats) m_stats->recordSongEnded(musicId, durationMs, positionMs);
}

void PlayHistoryReporter::recordSongSkipped(qint64 musicId, qint64 positionMs)
{
    if (m_stats) m_stats->recordSongSkipped(musicId, positionMs);
}
