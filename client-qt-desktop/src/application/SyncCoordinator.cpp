#include "SyncCoordinator.h"
#include "PlayerController.h"
#include "core/audio/AudioEngine.h"
#include "core/network/NetworkService.h"
#include "service/sync/SyncClient.h"
#include "ui/playbar/PlayerBar.h"
#include "utils/Logger.hpp"

#include <QTimer>
#include <QJsonObject>
#include <memory>

SyncCoordinator::SyncCoordinator(PlayerBar* playerBar, NetworkService* net,
                                 SyncClient* sync, QObject* parent)
    : QObject(parent)
    , m_playerBar(playerBar)
    , m_net(net)
    , m_sync(sync)
{
    setupConnections();
}

SyncCoordinator::~SyncCoordinator()
{
    if (m_connected) {
        disconnect(m_sync, nullptr, this, nullptr);
        disconnect(m_playerBar->controller(), nullptr, this, nullptr);
        disconnect(m_playerBar, nullptr, this, nullptr);
    }
}

void SyncCoordinator::start()
{
    // 上报设备信息
    QJsonObject deviceInfo;
    deviceInfo["deviceId"]   = m_sync->deviceId();
    deviceInfo["deviceName"] = m_sync->deviceName();
    deviceInfo["platform"]   = "qt";
    NetRequest req = NetRequest::makePost(0, "/device/report", deviceInfo, "device-report");
    m_net->send(req);

    // 启动同步轮询
    m_sync->start();
}

void SyncCoordinator::stop()
{
    m_sync->stop();
}

void SyncCoordinator::setupConnections()
{
    m_connected = true;

    // ====== Push：播放进度变化时上报 ======
    auto* ctrl = m_playerBar->controller();
    connect(m_playerBar, &PlayerBar::progressUpdated, this,
        [this](double cur, double /*dur*/, bool playing) {
            QJsonObject song = m_playerBar->controller()->currentSong();
            if (song.isEmpty()) return;
            qint64 musicId = static_cast<qint64>(song["musicId"].toDouble());
            int mode = m_playerBar->controller()->playMode();
            // 全链路统一：0=order 1=loop 2=random
            QString modeStr = (mode == 1) ? QStringLiteral("loop")
                            : (mode == 2) ? QStringLiteral("random")
                                          : QStringLiteral("order");
            QString musicName = song.value("name").toString();
            QString artist    = song.value("artist").toString();
            QString coverUrl  = song.value("cover").toString();
            m_sync->pushState(musicId, cur, playing, modeStr,
                              musicName, artist, coverUrl);
        });

    // Push：播放模式变化时上报
    connect(ctrl, &PlayerController::modeChanged, this, [this](int mode) {
        QJsonObject song = m_playerBar->controller()->currentSong();
        if (song.isEmpty()) return;
        qint64 musicId = static_cast<qint64>(song["musicId"].toDouble());
        double cur = m_playerBar->controller()->audioEngine()
                         ? (m_playerBar->controller()->audioEngine()->position() / 1000.0)
                         : 0.0;
        QString modeStr = (mode == 1) ? QStringLiteral("loop")
                        : (mode == 2) ? QStringLiteral("random")
                                      : QStringLiteral("order");
        QString musicName = song.value("name").toString();
        QString artist    = song.value("artist").toString();
        QString coverUrl  = song.value("cover").toString();
        m_sync->pushState(musicId, cur, true, modeStr,
                          musicName, artist, coverUrl);
    });

    // ====== Poll/WS：远端状态 → 跨端续播 ======
    connect(m_sync, &SyncClient::remoteStateChanged,
            this, &SyncCoordinator::handleRemoteState);
}

void SyncCoordinator::handleRemoteState(const QJsonObject& state)
{
    if (!state.contains("musicId")) return;
    qint64 musicId = state["musicId"].toVariant().toLongLong();
    if (musicId <= 0) return;

    // 后端 PlaySyncStateVO 字段：positionMs（毫秒）、activeDeviceName
    double curTime   = state.value("positionMs").toVariant().toLongLong() / 1000.0;
    bool   isPlaying = state.value("isPlaying").toBool(false);
    QString deviceName = state.value("activeDeviceName").toString();

    LOG_INFO("[SyncCoordinator] remoteStateChanged musicId=" << musicId
             << " time=" << curTime << " playing=" << isPlaying
             << " from=" << deviceName);

    fetchAndResume(musicId, curTime, isPlaying, deviceName);
}

void SyncCoordinator::fetchAndResume(qint64 musicId, double curTime,
                                     bool isPlaying, const QString& deviceName)
{
    NetRequest req = NetRequest::makeGet(0,
        QString("/music/%1").arg(musicId), "remote-resume");
    req.timeoutMs = 8000;
    quint64 sentId = m_net->send(req);

    auto conn = std::make_shared<QMetaObject::Connection>();
    *conn = connect(m_net, &NetworkService::responseReceived, this,
        [this, conn, sentId, curTime, isPlaying, deviceName, musicId]
        (quint64 reqId, const NetResponse& resp) {
        if (reqId != sentId) return;
        QObject::disconnect(*conn);

        if (!resp.isHttpOk()) {
            LOG_WARN("[SyncCoordinator] remote resume fetch failed, musicId=" << musicId);
            return;
        }
        QJsonObject song = resp.jsonData;
        if (song.isEmpty() || song["name"].toString().isEmpty()) return;

        LOG_INFO("[SyncCoordinator] remote resume playing: "
                 << song["name"].toString() << " from device=" << deviceName);
        m_playerBar->playSong(song);

        if (curTime > 0.5) {
            QTimer::singleShot(800, this, [this, curTime, isPlaying]() {
                auto* eng = m_playerBar->controller()->audioEngine();
                if (!eng) return;
                qint64 durMs = eng->duration();
                if (durMs <= 0) return;
                m_playerBar->seekTo(curTime / (durMs / 1000.0));

                if (!isPlaying) {
                    QTimer::singleShot(300, m_playerBar, &PlayerBar::togglePlay);
                }
            });
        }
    });
}
