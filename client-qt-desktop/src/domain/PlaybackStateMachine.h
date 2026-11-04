#pragma once

#include <QObject>
#include <QHash>
#include <QPair>

#include "domain/PlaybackModels.h"

// ============================================================
// Phase 2：PlaybackStateMachine —— 播放器全局状态机
//
// 替代 bool m_isPlaying + bool m_requestInFlight 两态设计
// 提供 12 种显式状态 + 迁移规则 + 保护条件
//
// 设计原则：
//  - 状态迁移必须显式调用（禁止隐式状态变更）
//  - Guard 条件阻止非法迁移（如 Playing→Retrying 不做 URL 请求）
//  - 每次迁移打印结构化日志
// ============================================================

/// 播放器全局状态（与 PlaybackSessionState 不同，这是面向外部的）
enum class PlaybackState {
    Idle,               // 初始状态，无歌曲加载
    FetchingUrl,        // 正在请求播放 URL
    PreparingMedia,     // QMediaPlayer 加载中（setSource 后，play 前）
    Buffering,          // 缓冲中（QMediaPlayer::BufferingMedia）
    Playing,            // 播放中
    Paused,             // 暂停
    Stopped,            // 停止（用户主动 stop）
    Retrying,           // 重试中（音质降级或退避）
    Error,              // 播放出错（不可恢复）
    Finished            // 播放结束（EndOfMedia）
};

inline QString playbackStateLabel(PlaybackState s) {
    switch (s) {
        case PlaybackState::Idle:           return QStringLiteral("Idle");
        case PlaybackState::FetchingUrl:    return QStringLiteral("FetchingUrl");
        case PlaybackState::PreparingMedia: return QStringLiteral("PreparingMedia");
        case PlaybackState::Buffering:      return QStringLiteral("Buffering");
        case PlaybackState::Playing:        return QStringLiteral("Playing");
        case PlaybackState::Paused:         return QStringLiteral("Paused");
        case PlaybackState::Stopped:        return QStringLiteral("Stopped");
        case PlaybackState::Retrying:       return QStringLiteral("Retrying");
        case PlaybackState::Error:          return QStringLiteral("Error");
        case PlaybackState::Finished:       return QStringLiteral("Finished");
    }
    return QStringLiteral("Unknown");
}

/// 状态机触发器（命名清晰，一一对应）
enum class PlaybackTrigger {
    RequestPlay,        // 用户请求播放新歌
    UrlFetched,         // URL 获取成功
    UrlFetchFailed,     // URL 获取失败
    MediaLoaded,        // QMediaPlayer 加载完成
    MediaBuffering,     // 缓冲中
    MediaPlaying,       // 开始播放
    MediaPaused,        // 暂停
    MediaStopped,       // 停止
    MediaEnded,         // 播放结束
    MediaError,         // 播放器错误
    RetryStarted,       // 开始重试
    RetrySuccess,       // 重试成功
    RetryExhausted,     // 重试耗尽
    Cancel             // 取消当前操作
};

class PlaybackStateMachine : public QObject
{
    Q_OBJECT
public:
    explicit PlaybackStateMachine(QObject* parent = nullptr);

    PlaybackState state() const { return m_state; }

    /// 触发状态迁移
    /// @return true 如果迁移成功，false 如果被 Guard 阻止
    bool fire(PlaybackTrigger trigger);

    /// 强制重置到 Idle（用于登出等场景）
    void reset();

signals:
    /// 状态变更事件（from → to，日志可追踪）
    void stateChanged(PlaybackState from, PlaybackState to);

    /// 需要外部执行的动作
    void actionRequired(const QString& action, quint64 context);

private:
    /// 执行状态迁移
    bool transitionTo(PlaybackState newState);

    /// Guard 条件检查
    bool canTransition(PlaybackState to) const;

    PlaybackState m_state = PlaybackState::Idle;

    // 迁移表：(当前状态, 触发器) → 目标状态
    using TransitionKey = QPair<PlaybackState, PlaybackTrigger>;
    QHash<TransitionKey, PlaybackState> m_transitions;

    void initTransitions();
};
