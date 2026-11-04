#include "repository/PlaybackRepository.h"
#include "core/network/NetworkService.h"
#include "utils/Logger.hpp"

#include <QTimer>

PlaybackRepository::PlaybackRepository(NetworkService* net, QObject* parent)
    : QObject(parent)
    , m_net(net)
{
    connect(m_net, &NetworkService::responseReceived, this, &PlaybackRepository::onNetResponse, Qt::QueuedConnection);
}

void PlaybackRepository::setLyricCache(LyricCache* cache)
{
    m_lyricCache = cache;
}

// ★ 统一响应路由
void PlaybackRepository::onNetResponse(quint64 requestId, const NetResponse& resp)
{
    auto it = m_pending.find(requestId);
    if (it == m_pending.end()) return;

    PendingReq pending = std::move(*it);
    m_pending.erase(it);

    if (pending.type == PendingReq::Lyric) {
        if (resp.isHttpOk() && pending.lyricCallback) {
            QString lrc;
            QString tlyric;
            QJsonValue lrcVal = resp.jsonData["lrc"];
            if (lrcVal.isString()) {
                lrc = lrcVal.toString();
            } else if (lrcVal.isObject()) {
                QJsonObject lrcObj = lrcVal.toObject();
                lrc = lrcObj["lyric"].toString();
                if (lrc.isEmpty()) lrc = lrcObj["lrc"].toString();
            }
            if (lrc.isEmpty()) lrc = resp.jsonData["lyric"].toString();

            QJsonValue tlyricVal = resp.jsonData["tlyric"];
            if (tlyricVal.isString()) {
                tlyric = tlyricVal.toString();
            } else if (tlyricVal.isObject()) {
                QJsonObject tlyricObj = tlyricVal.toObject();
                tlyric = tlyricObj["lyric"].toString();
                if (tlyric.isEmpty()) tlyric = tlyricObj["tlyric"].toString();
            }
            if (tlyric.isEmpty()) tlyric = resp.jsonData["trans"].toString();

            LOG_INFO("[PlaybackRepo::onNetResponse]"
                      << "lyric response, lrc.size=" << lrc.size()
                      << "trans.size=" << tlyric.size()
                      << "lrcType=" << (lrcVal.isObject() ? "object" : lrcVal.isString() ? "string" : "null")
                      << "preview=" << lrc.left(80));

            if (!lrc.isEmpty()) pending.lyricCallback({lrc, tlyric});
        }
        return;
    }

    // Primary / Netease
    if (resp.isHttpOk()) {
        // ★ 诊断：打印后端业务码和消息
        int bizCode = resp.jsonData["__code__"].toInt(0);
        QString bizMsg = resp.jsonData["__msg__"].toString();
        if (bizCode != 0 && bizCode != 200) {
            LOG_WARN("[PlaybackRepo::onNetResponse]"
                      << "backend biz error"
                      << "bizCode=" << bizCode
                      << "msg=" << bizMsg
                      << "url=" << resp.jsonData["url"].toString().left(80)
                      << "rawKeys=" << resp.jsonData.keys().join(","));
            if (pending.urlCallback) {
                pending.urlCallback(Result<PlaybackUrl>::failure(PlaybackError{
                    PlaybackErrorCode::PlatformApiError,
                    QStringLiteral("后端接口错误(biz=%1): %2").arg(bizCode).arg(bizMsg),
                    bizMsg, resp.httpStatusCode, 0, pending.quality}));
            }
            return;
        }

        auto url = parseUrlResponse(resp.jsonData, pending.quality,
            pending.type == PendingReq::Netease ? QStringLiteral("网易云") : QStringLiteral("主站"));
        if (url.has_value()) {
            if (pending.urlCallback)
                pending.urlCallback(Result<PlaybackUrl>::success(std::move(*url)));
            return;
        }

        // URL 为空 → 版权受限
        PlaybackError err = convertError(resp, pending.quality);
        if (pending.type == PendingReq::Primary && err.code == PlaybackErrorCode::NoLicense) {
            if (!pending.song.sourceId.isEmpty()) {
                LOG_INFO("[PlaybackRepo]" << "primary rejected (" << err.userFriendlyMessage() << "), try netease");
                emit sourceSwitched(m_activeSessionId, QStringLiteral("主站"), QStringLiteral("网易云"));
                fetchFromNetease(pending.song, pending.quality, pending.urlCallback);
                return;
            }
        }
        if (pending.urlCallback)
            pending.urlCallback(Result<PlaybackUrl>::failure(err));
        return;
    }

    // 网络错误
    if (pending.urlCallback)
        pending.urlCallback(Result<PlaybackUrl>::failure(convertError(resp, pending.quality)));
}

// ============================================================
// fetchUrl —— 单次获取
// ============================================================
void PlaybackRepository::fetchUrl(const Song& song, AudioQuality quality,
                                   std::function<void(Result<PlaybackUrl>)> callback)
{
    // ★ 诊断日志：定位路由失败根因
    LOG_INFO("[PlaybackRepo::fetchUrl]"
              << "musicId=" << song.musicId
              << "sourcePlatform=" << song.sourcePlatform
              << "sourceId=" << song.sourceId
              << "name=" << song.name.left(30)
              << "isValid=" << song.isValid()
              << "isPlayable=" << song.isPlayable());

    // ★ 按 sourcePlatform 路由播放接口（必须在 isValid() 之前，因为远程歌曲 musicId=0）
    //   - netease              → 网易云接口 /netease/song/url?id={sourceId}
    //   - local / 无平台标记  → 本地代理 /music/play/{musicId}
    if (song.sourcePlatform == QStringLiteral("netease")) {
        if (song.sourceId.isEmpty()) {
            callback(Result<PlaybackUrl>::failure(PlaybackError{
                PlaybackErrorCode::SourceUnavailable,
                QStringLiteral("无网易云音源ID"), {}, 0, 0, quality}));
            return;
        }
        LOG_INFO("[PlaybackRepo]" << "routing to netease endpoint, sourceId=" << song.sourceId);
        fetchFromNetease(song, quality, std::move(callback));
        return;
    }

    if (!song.isValid()) {
        callback(Result<PlaybackUrl>::failure(PlaybackError{
            PlaybackErrorCode::Unknown, QStringLiteral("无效歌曲"), {}, 0, 0, quality}));
        return;
    }

    qint64 musicId = song.musicId;

    NetRequest req = NetRequest::makeGet(0,
        QString("/music/play/%1").arg(musicId), "play");
    req.timeoutMs = 12000;

    quint64 reqId = m_net->send(req);
    PendingReq p;
    p.type = PendingReq::Primary;
    p.quality = quality;
    p.song = song;
    p.urlCallback = std::move(callback);
    m_pending[reqId] = std::move(p);
}

// ============================================================
// fetchFromPrimary
// ============================================================
void PlaybackRepository::fetchFromPrimary(const Song& song, AudioQuality quality,
                                           std::function<void(Result<PlaybackUrl>)> callback)
{
    qint64 musicId = song.musicId;
    NetRequest req = NetRequest::makeGet(0,
        QString("/music/play/%1").arg(musicId), "play-primary");
    req.timeoutMs = 12000;

    quint64 reqId = m_net->send(req);
    PendingReq p;
    p.type = PendingReq::Primary;
    p.quality = quality;
    p.song = song;
    p.urlCallback = std::move(callback);
    m_pending[reqId] = std::move(p);
}

// ============================================================
// fetchFromNetease
// ============================================================
void PlaybackRepository::fetchFromNetease(const Song& song, AudioQuality quality,
                                           std::function<void(Result<PlaybackUrl>)> callback)
{
    QString neteaseId = song.sourceId;
    if (neteaseId.isEmpty()) {
        callback(Result<PlaybackUrl>::failure(PlaybackError{
            PlaybackErrorCode::SourceUnavailable,
            QStringLiteral("无备用音源"), {}, 0, 0, quality}));
        return;
    }

    NetRequest req = NetRequest::makeGet(0,
        QString("/netease/song/url?id=%1").arg(neteaseId), "play-netease");
    req.extraHeaders["X-Platform-User-Id"] = QString::number(m_net->userId());
    req.timeoutMs = 12000;

    quint64 reqId = m_net->send(req);
    PendingReq p;
    p.type = PendingReq::Netease;
    p.quality = quality;
    p.song = song;
    p.urlCallback = std::move(callback);
    m_pending[reqId] = std::move(p);
}

// ============================================================
// fetchWithRetry
// ============================================================
void PlaybackRepository::fetchWithRetry(const Song& song, const RetryPolicy& policy,
                                         std::function<void(Result<PlaybackUrl>)> callback)
{
    struct RetryState {
        int attempt = 0;
        RetryPolicy policy;
        std::function<void(Result<PlaybackUrl>)> callback;
    };
    auto state = std::make_shared<RetryState>();
    state->policy = policy;
    state->callback = std::move(callback);

    auto tryNext = std::make_shared<std::function<void()>>();
    *tryNext = [this, song, state, tryNext]() mutable {
        if (state->attempt >= state->policy.maxRetries) {
            LOG_WARN("[PlaybackRepo]" << "retry exhausted, songId=" << song.musicId
                      << " attempts=" << state->attempt);
            if (state->callback) {
                state->callback(Result<PlaybackUrl>::failure(PlaybackError{
                    PlaybackErrorCode::SourceUnavailable,
                    QStringLiteral("所有音质均不可用"), {}, 0, state->attempt, AudioQuality::Unknown}));
            }
            return;
        }

        AudioQuality quality = state->policy.qualityForAttempt(state->attempt);

        auto doAttempt = [this, song, state, tryNext, quality]() {
            emit retryAttemptStarted(m_activeSessionId, state->attempt, quality, QStringLiteral("主站"));
            fetchUrl(song, quality, [state, tryNext, quality](Result<PlaybackUrl> result) {
                if (result.isSuccess()) {
                    if (state->callback) state->callback(std::move(result));
                    return;
                }
                bool canContinue = (result.error().isQualityDegradable() || result.error().isRetryable())
                                   && state->attempt < state->policy.maxRetries - 1;
                if (canContinue) {
                    state->attempt++;
                    (*tryNext)();
                } else {
                    if (state->callback) state->callback(std::move(result));
                }
            });
        };

        if (state->attempt > 0) {
            int delay = state->policy.delayForAttempt(state->attempt - 1);
            LOG_INFO("[PlaybackRepo]" << "retry #" << state->attempt << " delay=" << delay << "ms");
            QTimer::singleShot(delay, this, doAttempt);
        } else {
            doAttempt();
        }
    };
    (*tryNext)();
}

// ============================================================
// fetchLyric
// ============================================================
void PlaybackRepository::fetchLyric(const Song& song, std::function<void(const LyricData&)> callback)
{
    QString cacheKey;
    QString transCacheKey;
    if (song.sourcePlatform == QStringLiteral("netease")) {
        cacheKey = QString("netease_%1").arg(song.sourceId);
        transCacheKey = QString("netease_trans_%1").arg(song.sourceId);
    } else {
        cacheKey = QString("local_%1").arg(song.musicId);
        transCacheKey = QString("local_trans_%1").arg(song.musicId);
    }

    if (m_lyricCache) {
        QString cachedLyric = m_lyricCache->getLyricSync(cacheKey);
        QString cachedTrans = m_lyricCache->getLyricSync(transCacheKey);
        if (!cachedLyric.isEmpty()) {
            LOG_DEBUG("[PlaybackRepo::fetchLyric] cache hit for " << cacheKey);
            callback({cachedLyric, cachedTrans});
            return;
        }
    }

    auto cacheCallback = [this, cacheKey, transCacheKey, callback](const LyricData& data) {
        if (m_lyricCache && !data.lyric.isEmpty()) {
            m_lyricCache->putLyric(cacheKey, data.lyric);
        }
        if (m_lyricCache && !data.translation.isEmpty()) {
            m_lyricCache->putLyric(transCacheKey, data.translation);
        }
        callback(data);
    };

    if (song.sourcePlatform == QStringLiteral("netease")) {
        if (song.sourceId.isEmpty()) return;
        NetRequest req = NetRequest::makeGet(0,
            QString("/netease/lyric?id=%1").arg(song.sourceId), "lyric-netease");
        req.timeoutMs = 10000;
        quint64 reqId = m_net->send(req);
        PendingReq p;
        p.type = PendingReq::Lyric;
        p.lyricCallback = std::move(cacheCallback);
        m_pending[reqId] = std::move(p);
        return;
    }

    qint64 musicId = song.musicId;
    if (musicId <= 0) return;
    NetRequest req = NetRequest::makeGet(0,
        QString("/music/lyric/%1").arg(musicId), "lyric");

    quint64 reqId = m_net->send(req);
    PendingReq p;
    p.type = PendingReq::Lyric;
    p.lyricCallback = std::move(cacheCallback);
    m_pending[reqId] = std::move(p);
}

// ============================================================
// 静态工具
// ============================================================
PlaybackError PlaybackRepository::convertError(const NetResponse& resp, AudioQuality quality)
{
    if (resp.isNetworkFail()) {
        return {PlaybackErrorCode::NetworkError,
                resp.errorString.isEmpty() ? QStringLiteral("网络不可达") : resp.errorString,
                {}, 0, 0, quality};
    }
    if (resp.httpStatusCode == 502) {
        return {PlaybackErrorCode::Gateway502, QStringLiteral("网关异常"), {}, 502, 0, quality};
    }
    QString reason = resp.jsonData["reason"].toString();
    if (reason == QStringLiteral("digital_album_required"))
        return {PlaybackErrorCode::DigitalAlbumRequired, QStringLiteral("数字专辑"), reason, resp.httpStatusCode, 0, quality};
    if (reason == QStringLiteral("trial_only"))
        return {PlaybackErrorCode::TrialOnly, QStringLiteral("仅试听片段"), reason, resp.httpStatusCode, 0, quality};
    if (reason == QStringLiteral("no_license"))
        return {PlaybackErrorCode::NoLicense, QStringLiteral("无版权"), reason, resp.httpStatusCode, 0, quality};
    if (resp.jsonData["url"].toString().isEmpty())
        return {PlaybackErrorCode::UrlEmpty, QStringLiteral("播放地址为空"), reason, resp.httpStatusCode, 0, quality};
    return {PlaybackErrorCode::Unknown, QStringLiteral("未知错误"), reason, resp.httpStatusCode, 0, quality};
}

std::optional<PlaybackUrl> PlaybackRepository::parseUrlResponse(
    const QJsonObject& data, AudioQuality quality, const QString& sourceLabel)
{
    QString urlStr = data["url"].toString();
    if (urlStr.isEmpty()) return std::nullopt;
    PlaybackUrl pu;
    pu.url = QUrl(urlStr);
    pu.quality = quality;
    pu.isTrial = data["trial"].toBool(false);
    pu.expireAtSec = data["expireAt"].toVariant().toLongLong();
    pu.sourceLabel = sourceLabel;
    return pu;
}
