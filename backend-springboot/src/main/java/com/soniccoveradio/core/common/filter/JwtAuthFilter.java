package com.soniccoveradio.core.common.filter;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.jwt.JwtUtil;
import io.jsonwebtoken.Claims;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.security.authentication.UsernamePasswordAuthenticationToken;
import org.springframework.security.core.authority.SimpleGrantedAuthority;
import org.springframework.security.core.context.SecurityContextHolder;
import org.springframework.stereotype.Component;
import org.springframework.web.filter.OncePerRequestFilter;

import javax.servlet.FilterChain;
import javax.servlet.ServletException;
import javax.servlet.http.HttpServletRequest;
import javax.servlet.http.HttpServletResponse;
import java.io.IOException;
import java.util.Collections;

/**
 * JWT 鉴权过滤器
 *
 * <p>从 {@code Authorization: Bearer <token>} 头解析 JWT，提取 userId / username，
 * 填充到：
 * <ul>
 *   <li>{@link UserContext}（Service 层用）</li>
 *   <li>{@link SecurityContextHolder}（Spring Security 用）</li>
 * </ul>
 *
 * <p>同时把 {@code Terminal-Type} 头塞入 UserContext，供终端分流使用。
 *
 * <p>无论是否解析成功，都放行让后续过滤链处理（鉴权策略在 {@link com.soniccoveradio.config.SecurityConfig}）。
 */
@Slf4j
@Component
@RequiredArgsConstructor
public class JwtAuthFilter extends OncePerRequestFilter {

    private final JwtUtil jwtUtil;

    private static final String AUTH_HEADER = "Authorization";
    private static final String BEARER_PREFIX = "Bearer ";
    private static final String TERMINAL_HEADER = "Terminal-Type";

    @Override
    protected void doFilterInternal(HttpServletRequest req, HttpServletResponse resp, FilterChain chain)
            throws ServletException, IOException {
        String authHeader = req.getHeader(AUTH_HEADER);
        if (authHeader != null && authHeader.startsWith(BEARER_PREFIX)) {
            String token = authHeader.substring(BEARER_PREFIX.length());
            try {
                Claims claims = jwtUtil.parse(token);
                Long userId = null;
                Object uidObj = claims.get("uid");
                if (uidObj instanceof Number) {
                    userId = ((Number) uidObj).longValue();
                } else if (uidObj instanceof String) {
                    userId = Long.parseLong((String) uidObj);
                }
                String username = claims.get("username") == null ? null : String.valueOf(claims.get("username"));

                UserContext.setUserId(userId);
                UserContext.setUsername(username);

                // 填充 Spring Security Context，让 @PreAuthorize / anyRequest().authenticated() 生效
                UsernamePasswordAuthenticationToken auth = new UsernamePasswordAuthenticationToken(
                        userId, null, Collections.singleton(new SimpleGrantedAuthority("ROLE_USER"))
                );
                SecurityContextHolder.getContext().setAuthentication(auth);
            } catch (Exception e) {
                log.debug("[JwtAuthFilter] token parse failed: {}", e.getMessage());
                // 不抛异常，让 SecurityConfig 的 authenticationEntryPoint 统一返回 401
            }
        }

        String terminal = req.getHeader(TERMINAL_HEADER);
        if (terminal != null && !terminal.isEmpty()) {
            UserContext.setTerminal(terminal);
        }

        try {
            chain.doFilter(req, resp);
        } finally {
            // Tomcat 线程池复用线程，必须清理 ThreadLocal 避免污染下一个请求
            UserContext.clear();
            SecurityContextHolder.clearContext();
        }
    }
}
