$content = @"
package com.soniccoveradio.core.websocket;

import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Component;
import org.springframework.web.socket.WebSocketSession;

import java.io.IOException;
import java.util.List;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.CopyOnWriteArrayList;

@Slf4j
@Component
public class WebSocketManager {

    private final ConcurrentHashMap<Long, List<WebSocketSession>> userSessions = new ConcurrentHashMap<>();

    public void addSession(Long userId, WebSocketSession session) {
        userSessions.computeIfAbsent(userId, k -> new CopyOnWriteArrayList<>()).add(session);
        log.debug("[WebSocket] session added userId={} sessionId={}", userId, session.getId());
    }

    public void removeSession(Long userId, WebSocketSession session) {
        List<WebSocketSession> sessions = userSessions.get(userId);
        if (sessions != null) {
            sessions.remove(session);
            if (sessions.isEmpty()) {
                userSessions.remove(userId);
            }
            log.debug("[WebSocket] session removed userId={} sessionId={}", userId, session.getId());
        }
    }

    public void broadcast(Long userId, String message) {
        List<WebSocketSession> sessions = userSessions.get(userId);
        if (sessions == null || sessions.isEmpty()) {
            return;
        }

        for (WebSocketSession session : sessions) {
            if (session.isOpen()) {
                try {
                    session.sendMessage(new org.springframework.web.socket.TextMessage(message));
                } catch (IOException e) {
                    log.warn("[WebSocket] broadcast failed sessionId={}: {}", session.getId(), e.getMessage());
                }
            }
        }
        log.debug("[WebSocket] broadcast to {} sessions for userId={}", sessions.size(), userId);
    }

    public int getSessionCount(Long userId) {
        List<WebSocketSession> sessions = userSessions.get(userId);
        return sessions != null ? sessions.size() : 0;
    }
}
"@
Set-Content -Path "g:\GitLocal\lzjGlobalVideo\backend-springboot\src\main\java\com\soniccoveradio\core\websocket\WebSocketManager.java" -Value $content -Encoding UTF8
