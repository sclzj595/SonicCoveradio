#include "domain/PlaybackStateMachine.h"
#include "utils/Logger.hpp"

PlaybackStateMachine::PlaybackStateMachine(QObject* parent)
    : QObject(parent)
{
    initTransitions();
    LOG_INFO("[StateMachine]" << "created, initial state: Idle");
}

void PlaybackStateMachine::initTransitions()
{
    using S = PlaybackState;
    using T = PlaybackTrigger;

    // Idle → FetchingUrl: 用户请求播放
    m_transitions[{S::Idle,            T::RequestPlay}]    = S::FetchingUrl;

    // FetchingUrl → 成功/失败/取消/切歌
    m_transitions[{S::FetchingUrl,     T::UrlFetched}]     = S::PreparingMedia;
    m_transitions[{S::FetchingUrl,     T::UrlFetchFailed}] = S::Retrying;
    m_transitions[{S::FetchingUrl,     T::Cancel}]         = S::Stopped;
    m_transitions[{S::FetchingUrl,     T::RequestPlay}]    = S::FetchingUrl;  // ★ 允许取消当前请求，播放新歌

    // PreparingMedia → 成功/失败/切歌
    m_transitions[{S::PreparingMedia,  T::MediaLoaded}]    = S::Playing;
    m_transitions[{S::PreparingMedia,  T::MediaBuffering}] = S::Buffering;
    m_transitions[{S::PreparingMedia,  T::MediaPlaying}]   = S::Playing;  // ★ 播放信号可能先于缓冲到达
    m_transitions[{S::PreparingMedia,  T::MediaError}]     = S::Retrying;
    m_transitions[{S::PreparingMedia,  T::Cancel}]         = S::Stopped;
    m_transitions[{S::PreparingMedia,  T::RequestPlay}]    = S::FetchingUrl;  // ★ 允许放弃当前加载，播放新歌

    // Buffering → Playing / Error / Cancel / RequestPlay
    m_transitions[{S::Buffering,       T::MediaPlaying}]   = S::Playing;
    m_transitions[{S::Buffering,       T::MediaError}]     = S::Retrying;
    m_transitions[{S::Buffering,       T::Cancel}]         = S::Stopped;
    m_transitions[{S::Buffering,       T::RequestPlay}]    = S::FetchingUrl;

    // Playing → Pause/Stop/End/Error/RequestPlay
    m_transitions[{S::Playing,         T::MediaPaused}]    = S::Paused;
    m_transitions[{S::Playing,         T::MediaStopped}]   = S::Stopped;
    m_transitions[{S::Playing,         T::MediaEnded}]     = S::Finished;
    m_transitions[{S::Playing,         T::MediaError}]     = S::Retrying;
    m_transitions[{S::Playing,         T::RequestPlay}]    = S::FetchingUrl;

    // Paused → Resume/Stop/切歌
    m_transitions[{S::Paused,          T::MediaPlaying}]   = S::Playing;
    m_transitions[{S::Paused,          T::MediaStopped}]   = S::Stopped;
    m_transitions[{S::Paused,          T::RequestPlay}]    = S::FetchingUrl;  // ★ 允许在暂停状态下切歌

    // Stopped → 新播放
    m_transitions[{S::Stopped,         T::RequestPlay}]    = S::FetchingUrl;

    // Finished → 新播放（自动切歌或用户操作）
    m_transitions[{S::Finished,        T::RequestPlay}]    = S::FetchingUrl;
    m_transitions[{S::Finished,        T::MediaPlaying}]   = S::Playing;

    // Retrying → 成功/失败/中断重试切歌
    m_transitions[{S::Retrying,        T::RetrySuccess}]   = S::PreparingMedia;
    m_transitions[{S::Retrying,        T::RetryExhausted}] = S::Error;
    m_transitions[{S::Retrying,        T::Cancel}]         = S::Stopped;
    m_transitions[{S::Retrying,        T::RequestPlay}]    = S::FetchingUrl;  // ★ 允许中断重试，播放新歌

    // Error → 新播放（恢复）+ 扩展状态恢复能力
    m_transitions[{S::Error,           T::RequestPlay}]    = S::FetchingUrl;
    m_transitions[{S::Error,           T::Cancel}]         = S::Idle;
    m_transitions[{S::Error,           T::MediaPlaying}]   = S::Playing;
    m_transitions[{S::Error,           T::MediaBuffering}] = S::Buffering;
}

bool PlaybackStateMachine::fire(PlaybackTrigger trigger)
{
    TransitionKey key{m_state, trigger};
    auto it = m_transitions.find(key);
    if (it == m_transitions.end()) {
        LOG_DEBUG("[StateMachine]" << "transition denied: from=" << playbackStateLabel(m_state)
                  << " trigger=" << static_cast<int>(trigger));
        return false;
    }

    return transitionTo(it.value());
}

void PlaybackStateMachine::reset()
{
    if (m_state != PlaybackState::Idle) {
        LOG_INFO("[StateMachine]" << "force reset: " << playbackStateLabel(m_state) << " → Idle");
        auto old = m_state;
        m_state = PlaybackState::Idle;
        emit stateChanged(old, PlaybackState::Idle);
    }
}

bool PlaybackStateMachine::transitionTo(PlaybackState newState)
{
    // Guard: Retrying → Retrying 禁止（防止风暴）
    if (m_state == PlaybackState::Retrying && newState == PlaybackState::Retrying) {
        LOG_WARN("[StateMachine]" << "guard: deny Retrying→Retrying (storm prevention)");
        return false;
    }

    auto oldState = m_state;
    m_state = newState;

    LOG_INFO("[StateMachine]" << "transition: " << playbackStateLabel(oldState)
             << " → " << playbackStateLabel(newState));

    emit stateChanged(oldState, newState);
    return true;
}

bool PlaybackStateMachine::canTransition(PlaybackState to) const
{
    for (auto it = m_transitions.begin(); it != m_transitions.end(); ++it) {
        if (it.key().first == m_state && it.value() == to)
            return true;
    }
    return false;
}
