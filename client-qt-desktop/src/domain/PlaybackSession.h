#pragma once

#include "domain/PlaybackModels.h"
#include <QDateTime>
#include <optional>

// ============================================================
// Phase 1：PlaybackSession —— 一次播放请求的完整生命周期
//
// 生命周期：Created → Fetching → Preparing → Playing → Finished
//        任何异常 → Cancelled / Timeout / Error → Destroy
//
// 每个 Session 有唯一 sessionId，由 SessionManager 分配
// ============================================================

/// Session 状态（不同于 PlaybackStateMachine 的全局状态）
enum class PlaybackSessionState {
    Created,        // 刚创建
    Fetching,       // 正在获取 URL
    Preparing,      // URL 已获取，正在加载媒体
    Playing,        // 正在播放
    Paused,         // 暂停
    Finished,       // 正常结束
    Cancelled,      // 被取消（用户切歌、登出）
    Timeout,        // 超时
    Error,          // 异常终止
    Destroyed       // 已销毁（仅用于追踪）
};

inline QString sessionStateLabel(PlaybackSessionState s) {
    switch (s) {
        case PlaybackSessionState::Created:   return QStringLiteral("Created");
        case PlaybackSessionState::Fetching:  return QStringLiteral("Fetching");
        case PlaybackSessionState::Preparing: return QStringLiteral("Preparing");
        case PlaybackSessionState::Playing:   return QStringLiteral("Playing");
        case PlaybackSessionState::Paused:    return QStringLiteral("Paused");
        case PlaybackSessionState::Finished:  return QStringLiteral("Finished");
        case PlaybackSessionState::Cancelled: return QStringLiteral("Cancelled");
        case PlaybackSessionState::Timeout:   return QStringLiteral("Timeout");
        case PlaybackSessionState::Error:     return QStringLiteral("Error");
        case PlaybackSessionState::Destroyed: return QStringLiteral("Destroyed");
    }
    return QStringLiteral("Unknown");
}

class PlaybackSession {
public:
    quint64 sessionId = 0;
    Song song;
    AudioQuality requestedQuality = AudioQuality::Unknown;
    PlaybackSessionState state = PlaybackSessionState::Created;

    QDateTime createdAt;
    QDateTime finishedAt;
    std::optional<PlaybackError> lastError;
    int retryCount = 0;
    std::optional<PlaybackUrl> resolvedUrl;

    /// 是否为终态（不会再转换）
    bool isTerminal() const {
        switch (state) {
            case PlaybackSessionState::Finished:
            case PlaybackSessionState::Cancelled:
            case PlaybackSessionState::Error:
            case PlaybackSessionState::Timeout:
            case PlaybackSessionState::Destroyed:
                return true;
            default:
                return false;
        }
    }

    /// 是否活跃（非终态）
    bool isActive() const { return !isTerminal(); }

    /// 存活时间（ms）
    qint64 elapsedMs() const {
        if (!createdAt.isValid()) return 0;
        return finishedAt.isValid()
            ? createdAt.msecsTo(finishedAt)
            : createdAt.msecsTo(QDateTime::currentDateTimeUtc());
    }

    // ——— 状态标记（仅供 SessionManager 调用） ———
    void markFetching()      { state = PlaybackSessionState::Fetching; }
    void markPreparing(const PlaybackUrl& url) {
        resolvedUrl = url;
        state = PlaybackSessionState::Preparing;
    }
    void markPlaying()       { state = PlaybackSessionState::Playing; }
    void markPaused()        { state = PlaybackSessionState::Paused; }
    void markCancelled()     { finish(PlaybackSessionState::Cancelled); }
    void markTimeout()       { finish(PlaybackSessionState::Timeout); }
    void markError(const PlaybackError& e) {
        lastError = e;
        finish(PlaybackSessionState::Error);
    }
    void markFinished()      { finish(PlaybackSessionState::Finished); }

private:
    void finish(PlaybackSessionState s) {
        state = s;
        finishedAt = QDateTime::currentDateTimeUtc();
    }
};
