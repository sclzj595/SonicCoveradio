#pragma once

#include <QObject>
#include "domain/PlaybackModels.h"
#include "domain/PlaybackSession.h"
#include "domain/PlaybackStateMachine.h"

// ============================================================
// Phase 2：PlaybackEventBus —— 领域事件总线
//
// 统一事件发布/订阅，替代散落在各层的信号转发链
// 任何模块都可以 publish，任何模块都可以 subscribe
//
// 事件类型（值对象，只读）：
// ============================================================

struct PlayRequestedEvent   { Song song; };
struct PlaybackStartedEvent { quint64 sessionId; Song song; PlaybackUrl url; };
struct PlaybackPausedEvent  { quint64 sessionId; qint64 positionMs; };
struct PlaybackResumedEvent { quint64 sessionId; qint64 positionMs; };
struct PlaybackProgressEvent{ quint64 sessionId; double currentSec; double durationSec; bool isPlaying; };
struct PlaybackFinishedEvent{ quint64 sessionId; };
struct PlaybackErrorEvent   { quint64 sessionId; PlaybackError error; };
struct PlaybackRetryEvent   { quint64 sessionId; int retryCount; AudioQuality quality; };
struct SessionDestroyedEvent{ quint64 sessionId; PlaybackSessionState finalState; };
struct StateMachineEvent   { PlaybackState from; PlaybackState to; };

class PlaybackEventBus : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(PlaybackEventBus)
public:
    explicit PlaybackEventBus(QObject* parent = nullptr) : QObject(parent) {}

    // ——— 便捷发布方法 ———
    void publishPlayRequested(const Song& song);
    void publishPlaybackStarted(quint64 sessionId, const Song& song, const PlaybackUrl& url);
    void publishPlaybackPaused(quint64 sessionId, qint64 posMs);
    void publishPlaybackResumed(quint64 sessionId, qint64 posMs);
    void publishProgress(quint64 sessionId, double cur, double dur, bool playing);
    void publishPlaybackFinished(quint64 sessionId);
    void publishPlaybackError(quint64 sessionId, const PlaybackError& error);
    void publishRetry(quint64 sessionId, int count, AudioQuality q);
    void publishSessionDestroyed(quint64 sessionId, PlaybackSessionState state);
    void publishStateChanged(PlaybackState from, PlaybackState to);

signals:
    // ——— 领域事件信号（类型安全） ———
    void playbackRequested(const PlayRequestedEvent& e);
    void playbackStarted(const PlaybackStartedEvent& e);
    void playbackPaused(const PlaybackPausedEvent& e);
    void playbackResumed(const PlaybackResumedEvent& e);
    void playbackProgress(const PlaybackProgressEvent& e);
    void playbackFinished(const PlaybackFinishedEvent& e);
    void playbackError(const PlaybackErrorEvent& e);
    void playbackRetry(const PlaybackRetryEvent& e);
    void sessionDestroyed(const SessionDestroyedEvent& e);
    void stateMachineChanged(const StateMachineEvent& e);
};
