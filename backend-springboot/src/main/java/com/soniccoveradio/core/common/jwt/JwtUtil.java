package com.soniccoveradio.core.common.jwt;

import io.jsonwebtoken.Claims;
import io.jsonwebtoken.Jws;
import io.jsonwebtoken.Jwts;
import io.jsonwebtoken.SignatureAlgorithm;
import io.jsonwebtoken.security.Keys;
import lombok.extern.slf4j.Slf4j;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.stereotype.Component;

import javax.annotation.PostConstruct;
import javax.crypto.SecretKey;
import java.nio.charset.StandardCharsets;
import java.util.Date;
import java.util.HashMap;
import java.util.Map;

/**
 * JWT 工具类（基于 jjwt 0.11.5）
 *
 * <p>对应 application.yml 中 {@code soniccoveradio.jwt} 节点
 *
 * <p>Token Payload:
 * <pre>
 * {
 *   "sub": "42",                  // userId 字符串
 *   "uid": 42,                    // userId 数值
 *   "type": "ACCESS" / "REFRESH",
 *   "iat": 1788666666,
 *   "exp": 1788673866
 * }
 * </pre>
 */
@Slf4j
@Component
public class JwtUtil {

    @Value("${vibemusic.jwt.secret}")
    private String secret;

    @Value("${vibemusic.jwt.access-token-ttl}")
    private long accessTokenTtl;

    @Value("${vibemusic.jwt.refresh-token-ttl}")
    private long refreshTokenTtl;

    private SecretKey signingKey;

    @PostConstruct
    public void init() {
        if (secret == null) {
            log.error("[JwtUtil] secret is null, check configuration: vibemusic.jwt.secret");
            throw new IllegalStateException("JWT secret configuration is missing: vibemusic.jwt.secret");
        }
        byte[] keyBytes = secret.getBytes(StandardCharsets.UTF_8);
        if (keyBytes.length < 32) {
            log.warn("[JwtUtil] secret length {} bytes, requires at least 32 bytes for HS256", keyBytes.length);
            throw new IllegalStateException("JWT secret must be at least 32 bytes for HS256, current: " + keyBytes.length + " bytes");
        }
        this.signingKey = Keys.hmacShaKeyFor(keyBytes);
        log.info("[JwtUtil] initialized with secret length: {} bytes", keyBytes.length);
    }

    /** 生成 Access Token（默认 2 小时） */
    public String generateAccessToken(Long userId, String username) {
        return buildToken(userId, username, accessTokenTtl, "ACCESS");
    }

    /** 生成 Refresh Token（默认 7 天） */
    public String generateRefreshToken(Long userId, String username) {
        return buildToken(userId, username, refreshTokenTtl, "REFRESH");
    }

    private String buildToken(Long userId, String username, long ttlSec, String type) {
        Map<String, Object> claims = new HashMap<>(4);
        claims.put("uid", userId);
        claims.put("username", username == null ? "" : username);
        claims.put("type", type);
        Date now = new Date();
        return Jwts.builder()
                .setClaims(claims)
                .setSubject(String.valueOf(userId))
                .setIssuedAt(now)
                .setExpiration(new Date(now.getTime() + ttlSec * 1000L))
                .signWith(signingKey, SignatureAlgorithm.HS256)
                .compact();
    }

    /** 解析 Token，失败抛 JwtException */
    public Claims parse(String token) {
        Jws<Claims> jws = Jwts.parserBuilder()
                .setSigningKey(signingKey)
                .build()
                .parseClaimsJws(token);
        return jws.getBody();
    }

    public Long extractUserId(String token) {
        Object uid = parse(token).get("uid");
        if (uid instanceof Number) {
            return ((Number) uid).longValue();
        }
        if (uid instanceof String) {
            return Long.parseLong((String) uid);
        }
        return null;
    }

    public String extractUsername(String token) {
        Object v = parse(token).get("username");
        return v == null ? null : String.valueOf(v);
    }

    public boolean isAccessToken(String token) {
        return "ACCESS".equals(parse(token).get("type"));
    }

    public boolean isValid(String token) {
        try {
            parse(token);
            return true;
        } catch (Exception e) {
            log.debug("[JwtUtil] invalid token: {}", e.getMessage());
            return false;
        }
    }
}
