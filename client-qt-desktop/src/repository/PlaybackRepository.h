#pragma once

#include <QObject>
#include <QHash>
#include <functional>
#include <QString>

#include "domain/PlaybackModels.h"
#include "domain/RetryPolicy.h"
#include "core/cache/LyricCache.h"

class NetworkService;
struct NetResponse;

struct LyricData {
    QString lyric;       ///< 原词歌词
    QString translation; ///< 翻译歌词
};

class PlaybackRepository : public QObject
{
    Q_OBJECT
public:
    explicit PlaybackRepository(NetworkService* net, QObject* parent = nullptr);

    void setLyricCache(LyricCache* cache);

    /// 单次获取播放 URL（无重试）
    void fetchUrl(const Song& song, AudioQuality quality,
                  std::function<void(Result<PlaybackUrl>)> callback);

    /// 带音质降级的重试获取
    void fetchWithRetry(const Song& song, const RetryPolicy& policy,
                        std::function<void(Result<PlaybackUrl>)> callback);

    /// 获取歌词（包含翻译）
    void fetchLyric(const Song& song, std::function<void(const LyricData&)> callback);

signals:
    void retryAttemptStarted(quint64 sessionId, int attempt, AudioQuality quality, const QString& source);
    void sourceSwitched(quint64 sessionId, const QString& from, const QString& to);

private:
    void onNetResponse(quint64 requestId, const NetResponse& resp);

    // ★ 挂起的请求
    struct PendingReq {
        enum Type { Primary, Netease, Lyric };
        Type type;
        AudioQuality quality;
        Song song;
        std::function<void(Result<PlaybackUrl>)> urlCallback;
        std::function<void(const LyricData&)> lyricCallback;
    };

    void fetchFromPrimary(const Song& song, AudioQuality quality,
                          std::function<void(Result<PlaybackUrl>)> callback);
    void fetchFromNetease(const Song& song, AudioQuality quality,
                          std::function<void(Result<PlaybackUrl>)> callback);

    static PlaybackError convertError(const NetResponse& netResult, AudioQuality quality);
    static std::optional<PlaybackUrl> parseUrlResponse(const QJsonObject& data, AudioQuality quality,
                                                        const QString& sourceLabel);

    NetworkService* m_net;
    LyricCache* m_lyricCache = nullptr;
    QHash<quint64, PendingReq> m_pending;
    int m_activeSessionId = 0;
};
