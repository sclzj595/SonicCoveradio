#pragma once

#include <QObject>
#include <QHash>
#include <vector>
#include <memory>

#include "domain/PlaybackSession.h"

// ============================================================
// Phase 2：PlaybackSessionManager —— Session 生命周期管理
//
// 职责：
//  - createSession(song, quality) → 自动 cancel 旧 session
//  - finishCurrentSession(finalState)
//  - cancelAll() — 登出时调用
//  - 指标：activeSession(), hasActiveSession()
//
// 保证：
//  - 同时只有一个 active session
//  - 新 session 创建时旧 session 自动 cancel
//  - 所有结束路径必须经过 finishCurrentSession
// ============================================================

class PlaybackSessionManager : public QObject
{
    Q_OBJECT
public:
    explicit PlaybackSessionManager(QObject* parent = nullptr);

    /// 创建新 Session（自动取消旧的）
    PlaybackSession* createSession(const Song& song, AudioQuality quality);

    /// 取消当前（如切歌）
    void cancelCurrent();

    /// 完成当前 Session
    void finishCurrent(PlaybackSessionState finalState);

    /// 取消所有（登出时）
    void cancelAll();

    // ——— 查询 ———
    PlaybackSession* activeSession() const { return m_activeSession; }
    bool hasActiveSession() const { return m_activeSession && m_activeSession->isActive(); }
    int totalCreated() const { return m_sessions.size(); }
    quint64 activeSessionId() const { return m_activeSession ? m_activeSession->sessionId : 0; }

signals:
    void sessionCreated(quint64 sessionId, const Song& song);
    void sessionFinished(quint64 sessionId, PlaybackSessionState finalState);
    void sessionRetrying(quint64 sessionId, int retryCount, AudioQuality quality);

private:
    void destroySession(PlaybackSession* session, PlaybackSessionState finalState);

    // 存储所有 Session 用于追踪和调试（限制 max 100）
    // 使用 std::vector（unique_ptr 不可复制，QVector 要求可复制）
    std::vector<std::unique_ptr<PlaybackSession>> m_sessions;
    PlaybackSession* m_activeSession = nullptr;
    quint64 m_sessionIdCounter = 0;
    static constexpr int kMaxSessions = 100;
};
