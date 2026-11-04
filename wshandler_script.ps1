$content = @"
package com.soniccoveradio.core.websocket;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.dto.vo.PlaySyncStateVO;
import com.fasterxml.jackson.databind.ObjectMapper;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Component;
import org.springframework.web.socket.CloseStatus;
import org.springframework.web.socket.TextMessage;
import org.springframework.web.socket.WebSocketSession;
import org.springframework.web.socket.handler.TextWebSocketHandler;

import java.io.IOException;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;

@Slf4j
@Component
@RequiredArgsConstructor
public class PlaySyncWSHandler extends TextWebSocketHandler {

    private final WebSocketManager webSocketManager;
    private final ObjectMapper objectMapper;

    private final Map<String, Long> sessionUserIdMap = new ConcurrentHashMap<>();

    @Override
    public void afterConnectionEstablished(WebSocketSession session) throws Exception {
        String token = getTokenFromQuery(session);
        String deviceId = getDeviceIdFromQuery(session);

        if (token == null || deviceId == null) {
            session.close(CloseStatus.BAD_DATA);
            return;
        }

        try {
            Long userId = UserContext.extractUserIdFromToken(token);
            if (userId == null) {
                session.close(CloseStatus.BAD_DATA);
                return;
            }

            sessionUserIdMap.put(session.getId(), userId);
            webSocketManager.addSession(userId, session);

            log.info("[WebSocket] connection established userId={} sessionId={} deviceId={}",
                    userId, session.getId(), deviceId);
        } catch (Exception e) {
            log.warn("[WebSocket] auth failed: {}", e.getMessage());
            session.close(CloseStatus.BAD_DATA);
        }
    }

    @Override
    protected void handleTextMessage(WebSocketSession session, TextMessage message) throws Exception {
        String payload = message.getPayload();
        Long userId = sessionUserIdMap.get(session.getId());

        if (userId == null) {
            return;
        }

        try {
            Map<String, Object> msg = objectMapper.readValue(payload, Map.class);
            String type = (String) msg.get("type");

            if ("heartbeat".equals(type)) {
                sendMessage(session, Map.of("type", "heartbeat_ack", "ts", System.currentTimeMillis()));
            }
        } catch (Exception e) {
            log.warn("[WebSocket] handle message failed: {}", e.getMessage());
        }
    }

    @Override
    public void afterConnectionClosed(WebSocketSession session, CloseStatus status) throws Exception {
        Long userId = sessionUserIdMap.remove(session.getId());
        if (userId != null) {
            webSocketManager.removeSession(userId, session);
            log.info("[WebSocket] connection closed userId={} sessionId={} status={}",
                    userId, session.getId(), status);
        }
    }

    public void sendStateChanged(Long userId, PlaySyncStateVO state) {
        try {
            String message = objectMapper.writeValueAsString(Map.of(
                    "type", "state_changed",
                    "data", state
            ));
            webSocketManager.broadcast(userId, message);
        } catch (Exception e) {
            log.warn("[WebSocket] sendStateChanged failed: {}", e.getMessage());
        }
    }

    private String getTokenFromQuery(WebSocketSession session) {
        return session.getUri().getQuery().split("&").stream()
                .filter(p -> p.startsWith("token="))
                .map(p -> p.substring(6))
                .findFirst()
                .orElse(null);
    }

    private String getDeviceIdFromQuery(WebSocketSession session) {
        return session.getUri().getQuery().split("&").stream()
                .filter(p -> p.startsWith("deviceId="))
                .map(p -> p.substring(9))
                .findFirst()
                .orElse(null);
    }

    private void sendMessage(WebSocketSession session, Map<String, Object> data) throws IOException {
        String json = objectMapper.writeValueAsString(data);
        session.sendMessage(new TextMessage(json));
    }
}
"@
Set-Content -Path "g:\GitLocal\lzjGlobalVideo\backend-springboot\src\main\java\com\soniccoveradio\core\websocket\PlaySyncWSHandler.java" -Value $content -Encoding UTF8
