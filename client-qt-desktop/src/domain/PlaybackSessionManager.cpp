#include "domain/PlaybackSessionManager.h"
#include "utils/Logger.hpp"

PlaybackSessionManager::PlaybackSessionManager(QObject* parent)
    : QObject(parent)
{
}

PlaybackSession* PlaybackSessionManager::createSession(const Song& song, AudioQuality quality)
{
    // 取消当前活跃 Session
    if (m_activeSession && m_activeSession->isActive()) {
        cancelCurrent();
    }

    // 限制总 session 数（FIFO 淘汰最旧的）
    if (m_sessions.size() >= kMaxSessions) {
        LOG_WARN("[SessionManager]" << "session limit reached, removing oldest");
        m_sessions.erase(m_sessions.begin());  // FIFO 淘汰最旧的
    }

    auto session = std::make_unique<PlaybackSession>();
    session->sessionId = ++m_sessionIdCounter;
    session->song = song;
    session->requestedQuality = quality;
    session->createdAt = QDateTime::currentDateTimeUtc();
    session->state = PlaybackSessionState::Created;

    m_activeSession = session.get();
    m_sessions.push_back(std::move(session));

    LOG_INFO("[SessionManager]" << "session created"
             << " sessionId=" << m_activeSession->sessionId
             << " musicId=" << song.musicId
             << " quality=" << audioQualityLabel(quality));

    emit sessionCreated(m_activeSession->sessionId, song);
    return m_activeSession;
}

void PlaybackSessionManager::cancelCurrent()
{
    if (!m_activeSession || !m_activeSession->isActive()) return;

    LOG_INFO("[SessionManager]" << "cancelling sessionId=" << m_activeSession->sessionId);
    destroySession(m_activeSession, PlaybackSessionState::Cancelled);
}

void PlaybackSessionManager::finishCurrent(PlaybackSessionState finalState)
{
    if (!m_activeSession) return;
    if (m_activeSession->isTerminal()) return;

    LOG_INFO("[SessionManager]" << "finishing sessionId=" << m_activeSession->sessionId
             << " state=" << sessionStateLabel(finalState)
             << " elapsedMs=" << m_activeSession->elapsedMs());

    destroySession(m_activeSession, finalState);
}

void PlaybackSessionManager::cancelAll()
{
    LOG_INFO("[SessionManager]" << "cancelling all sessions, total=" << m_sessions.size());

    // 先完成当前活跃 session
    if (m_activeSession && m_activeSession->isActive()) {
        destroySession(m_activeSession, PlaybackSessionState::Cancelled);
    }

    // 标记所有 session 为 finished（保留历史记录）
    for (const auto& s : m_sessions) {
        if (s->isActive()) {
            s->markCancelled();
        }
    }

    m_activeSession = nullptr;
    LOG_INFO("[SessionManager]" << "all sessions cancelled");
}

void PlaybackSessionManager::destroySession(PlaybackSession* session, PlaybackSessionState finalState)
{
    if (!session) return;

    switch (finalState) {
        case PlaybackSessionState::Cancelled: session->markCancelled(); break;
        case PlaybackSessionState::Finished:  session->markFinished();  break;
        case PlaybackSessionState::Error:     /* 由外部 markError 设置 */ break;
        case PlaybackSessionState::Timeout:   session->markTimeout();   break;
        default: break;
    }

    emit sessionFinished(session->sessionId, finalState);

    if (m_activeSession == session) {
        m_activeSession = nullptr;
    }
}
