$content = @"
package com.soniccoveradio.core.websocket;

import lombok.RequiredArgsConstructor;
import org.springframework.context.annotation.Configuration;
import org.springframework.web.socket.config.annotation.EnableWebSocket;
import org.springframework.web.socket.config.annotation.WebSocketConfigurer;
import org.springframework.web.socket.config.annotation.WebSocketHandlerRegistry;

@Configuration
@EnableWebSocket
@RequiredArgsConstructor
public class WebSocketConfig implements WebSocketConfigurer {

    private final PlaySyncWSHandler playSyncWSHandler;

    @Override
    public void registerWebSocketHandlers(WebSocketHandlerRegistry registry) {
        registry.addHandler(playSyncWSHandler, "/ws/sync")
                .setAllowedOriginPatterns("*");
    }
}
"@
Set-Content -Path "g:\GitLocal\lzjGlobalVideo\backend-springboot\src\main\java\com\soniccoveradio\core\websocket\WebSocketConfig.java" -Value $content -Encoding UTF8
