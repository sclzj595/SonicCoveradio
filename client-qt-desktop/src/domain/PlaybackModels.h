#pragma once

#include <QString>
#include <QUrl>
#include <QDateTime>
#include <QJsonObject>
#include <QJsonArray>
#include <QVector>
#include <optional>
#include <variant>

// ============================================================
// Phase 1：播放器领域模型
// 替代裸 QJsonObject / (int code, QJsonObject) 散落解析
// 所有 JSON 解析集中在此
// ============================================================

// ———————— 音质等级 ————————
enum class AudioQuality {
    Standard = 0,   // standard    (128k)
    ExHigh = 1,     // exhigh      (192k)
    Lossless = 2,   // lossless    (FLAC)
    HiRes = 3,      // hires       (24bit/96kHz)
    JYMaster = 4,   // jymaster    (臻品母带)
    JYEffect = 5,   // jyeffect    (臻品全景声)
    Unknown = 99
};

/// 音质降级链（从高到低，RetryPolicy 使用）
/// ★ 默认优先 Standard 标准音质，避免 Node 后端超清母带超时
/// 降级时依次尝试更高音质：ExHigh → Lossless → HiRes → JYMaster
inline const QVector<AudioQuality> kQualityDegradationChain = {
    AudioQuality::Standard,   // ★ 默认首选，Node 接口响应最快
    AudioQuality::ExHigh,
    AudioQuality::Lossless,
    AudioQuality::HiRes,
    AudioQuality::JYMaster
};

inline QString audioQualityLabel(AudioQuality q) {
    switch (q) {
        case AudioQuality::Standard: return QStringLiteral("standard");
        case AudioQuality::ExHigh:   return QStringLiteral("exhigh");
        case AudioQuality::Lossless: return QStringLiteral("lossless");
        case AudioQuality::HiRes:    return QStringLiteral("hires");
        case AudioQuality::JYMaster: return QStringLiteral("jymaster");
        case AudioQuality::JYEffect: return QStringLiteral("jyeffect");
        default:                     return QStringLiteral("unknown");
    }
}

/**
 * @brief 歌曲领域对象（替代裸 QJsonObject 散落解析）
 *
 * fromJson() / toJson() 集中管控 JSON 解析，消除各页面重复的 json["xxx"]。
 * 兼容搜索接口返回的 id→musicId、title→name 字段映射。
 */
struct Song {
    qint64  musicId    = 0;        ///< 歌曲 ID
    QString name;                   ///< 歌曲名
    QString artist;                 ///< 歌手
    QString album;                  ///< 专辑
    QString coverUrl;               ///< 封面 URL
    qint64  durationMs = 0;         ///< 时长（毫秒）
    QString sourceId;               ///< 网易云/QQ音乐 平台 ID
    QString sourcePlatform;         ///< 平台来源："netease" / "qqmusic" / "local"

    /**
     * @brief 从 QJsonObject 解析
     *
     * 兼容字段映射（后端不同接口字段名差异统一在此处理）：
     *   - id → musicId
     *   - title → name
     */
    static Song fromJson(const QJsonObject& obj);

    /** @brief 转为 QJsonObject（兼容旧 UI 层过渡期使用） */
    QJsonObject toJson() const;

    /** @brief 是否有效（本地歌曲：musicId > 0 且 name 非空） */
    bool isValid() const { return musicId > 0 && !name.isEmpty(); }

    /** @brief 是否可播放（本地歌曲 或 有 sourceId 的远程歌曲） */
    bool isPlayable() const {
        if (musicId > 0) return !name.isEmpty();
        return !sourceId.isEmpty() && sourcePlatform != QStringLiteral("local") && !name.isEmpty();
    }
};

// ———————— 播放 URL 结果 ————————
struct PlaybackUrl {
    QUrl url;
    AudioQuality quality = AudioQuality::Unknown;
    bool isTrial = false;                // 试听片段
    qint64 expireAtSec = 0;             // URL 过期时间戳（秒）
    QString sourceLabel;                // "主站" / "网易云" / "QQ音乐"

    bool isValid() const { return !url.isEmpty(); }
};

// ———————— 统一错误码 ————————
enum class PlaybackErrorCode {
    None = 0,
    // 网络层
    Timeout,                // 请求超时
    NetworkError,           // 网络不可达
    Gateway502,             // 502 Bad Gateway
    // 协议/解析层
    JsonParseError,         // JSON 解析失败
    UrlEmpty,               // URL 为空
    // 业务层
    TrialOnly,              // 仅试听
    RegionBlocked,          // 地区限制
    DigitalAlbumRequired,   // 数字专辑
    NoLicense,              // 无版权
    SourceUnavailable,      // 音源不可用（所有渠道均失败）
    // 系统层
    MediaLoadFailed,        // QMediaPlayer 加载失败
    MediaError,             // QMediaPlayer 播放错误
    // 后端业务层
    PlatformApiError,       // 后端 API 返回业务错误码（如 4005），不可重试
    Unknown = 999
};

// ———————— 播放错误（领域对象） ————————
struct PlaybackError {
    PlaybackErrorCode code = PlaybackErrorCode::None;
    QString description;
    QString rawReason;              // 原始 reason 字段（调试用）
    int httpStatusCode = 0;
    int retryCount = 0;
    AudioQuality attemptedQuality = AudioQuality::Unknown;

    /// 是否可重试（网络临时错误）
    bool isRetryable() const {
        switch (code) {
            case PlaybackErrorCode::Timeout:
            case PlaybackErrorCode::NetworkError:
            case PlaybackErrorCode::Gateway502:
            case PlaybackErrorCode::UrlEmpty:
            case PlaybackErrorCode::SourceUnavailable:
                return true;
            case PlaybackErrorCode::PlatformApiError:  // 后端明确拒绝，重试无意义
            default:
                return false;
        }
    }

    /// 是否可通过音质降级重试
    bool isQualityDegradable() const {
        switch (code) {
            case PlaybackErrorCode::SourceUnavailable:
            case PlaybackErrorCode::UrlEmpty:
                return true;
            case PlaybackErrorCode::PlatformApiError:  // 后端错误码，降级无效
            default:
                return false;
        }
    }

    /// UI 展示用文案
    QString userFriendlyMessage() const;
};

// ———————— Result 模式（成功/失败二选一） ————————
template<typename T>
class Result {
public:
    static Result<T> success(T value) {
        Result r; r.m_value = std::move(value); return r;
    }
    static Result<T> failure(PlaybackError error) {
        Result r; r.m_error = std::move(error); return r;
    }

    bool isSuccess() const { return m_value.has_value(); }
    bool isFailure() const { return m_error.has_value(); }

    const T& value() const { return *m_value; }
    T& value() { return *m_value; }
    const PlaybackError& error() const { return *m_error; }
    PlaybackError takeError() { return std::move(*m_error); }

private:
    std::optional<T> m_value;
    std::optional<PlaybackError> m_error;
};

// ———————— 网络结果（Phase 1 新增，NetworkWorker 统一返回） ————————
struct NetworkResult {
    int httpStatusCode = 0;
    QJsonObject jsonData;
    QByteArray rawBody;
    qint64 elapsedMs = 0;
    QString errorString;

    bool isHttpOk() const { return httpStatusCode >= 200 && httpStatusCode < 300; }
    bool isNetworkError() const { return httpStatusCode == 0; }

    /// 快速构造
    static NetworkResult ok(int httpStatus, const QJsonObject& data, qint64 elapsed = 0) {
        return {httpStatus, data, {}, elapsed, {}};
    }
    static NetworkResult networkFail(qint64 elapsed = 0, const QString& err = {}) {
        return {0, {}, {}, elapsed, err.isEmpty() ? QStringLiteral("Network unreachable") : err};
    }
    static NetworkResult httpErr(int httpStatus, const QJsonObject& data = {}, qint64 elapsed = 0) {
        return {httpStatus, data, {}, elapsed, {}};
    }
};
