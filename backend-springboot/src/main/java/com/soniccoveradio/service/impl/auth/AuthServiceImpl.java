package com.soniccoveradio.service.impl.auth;

import com.alibaba.fastjson2.JSONObject;
import com.soniccoveradio.core.common.exception.BizException;
import com.soniccoveradio.core.common.jwt.JwtUtil;
import com.soniccoveradio.dto.auth.LoginDTO;
import com.soniccoveradio.dto.auth.RegisterDTO;
import com.soniccoveradio.dto.vo.LoginVO;
import com.soniccoveradio.dto.vo.UserProfileVO;
import com.soniccoveradio.entity.business.UserEntity;
import com.soniccoveradio.service.auth.AuthService;
import com.soniccoveradio.service.user.UserCacheService;
import com.soniccoveradio.service.user.UserService;
import io.jsonwebtoken.Claims;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.data.redis.core.StringRedisTemplate;
import org.springframework.security.crypto.password.PasswordEncoder;
import org.springframework.stereotype.Service;
import org.springframework.util.DigestUtils;

import java.nio.charset.StandardCharsets;
import java.util.Date;
import java.util.concurrent.TimeUnit;

/**
 * {@link AuthService} 默认实现
 *
 * <p>协调者角色：组合 UserService（用户数据）+ JwtUtil（Token）+ PasswordEncoder（密码校验）
 * + UserCacheService（Redis 缓存），不持有领域状态，保持单一职责。
 */
@Slf4j
@Service
@RequiredArgsConstructor
public class AuthServiceImpl implements AuthService {

    private static final String BLACKLIST_PREFIX = "jwt:blacklist:";
    private static final int BLACKLIST_HASH_LEN = 16;

    private final UserService userService;
    private final JwtUtil jwtUtil;
    private final PasswordEncoder passwordEncoder;
    private final UserCacheService userCacheService;
    private final StringRedisTemplate stringRedisTemplate;

    @Override
    public LoginVO register(RegisterDTO dto) {
        UserEntity u = userService.register(
                dto.getUsername(), dto.getPassword(), dto.getNickname(), dto.getEmail(), dto.getPhone());
        // 注册后写入缓存
        userCacheService.cacheOnLogin(u);
        return toLoginVO(u);
    }

    @Override
    public LoginVO login(LoginDTO dto) {
        UserEntity u = userService.findByUsername(dto.getUsername());
        // 用户名不存在与密码错误统一返回同一文案，避免账号枚举
        if (u == null || !passwordEncoder.matches(dto.getPassword(), u.getPassword())) {
            throw BizException.of(1002, "用户名或密码错误");
        }
        if (u.getStatus() != null && u.getStatus() == 0) {
            throw BizException.of(1003, "账号已禁用");
        }
        // 登录成功后写入 Redis 缓存
        userCacheService.cacheOnLogin(u);
        return toLoginVO(u);
    }

    @Override
    public String refresh(String refreshToken) {
        if (!jwtUtil.isValid(refreshToken)) {
            throw BizException.of(1004, "refresh token 无效或已过期");
        }
        // 黑名单检查（登出后吊销，被盗 token 无法继续刷新）
        if (isBlacklisted(refreshToken)) {
            log.warn("[Auth] refresh blocked by blacklist, tokenHash={}", tokenHash(refreshToken));
            throw BizException.of(1006, "refresh token 已被吊销");
        }
        Long userId = jwtUtil.extractUserId(refreshToken);
        String username = jwtUtil.extractUsername(refreshToken);
        // refresh 时更新缓存
        userCacheService.refreshCache(userId);
        return jwtUtil.generateAccessToken(userId, username);
    }

    @Override
    public void logout(String refreshToken) {
        if (refreshToken == null || refreshToken.isEmpty()) {
            return;
        }
        Claims claims;
        try {
            claims = jwtUtil.parse(refreshToken);
        } catch (Exception e) {
            // token 已无效（过期/伪造），无需再加入黑名单
            log.debug("[Auth] logout with invalid token, skip blacklist: {}", e.getMessage());
            return;
        }
        Long userId = null;
        Object uid = claims.get("uid");
        if (uid instanceof Number) {
            userId = ((Number) uid).longValue();
        } else if (uid instanceof String) {
            try {
                userId = Long.parseLong((String) uid);
            } catch (NumberFormatException ignore) {
                // ignore
            }
        }
        Date exp = claims.getExpiration();
        long remainingSec = exp == null ? 0L : (exp.getTime() - System.currentTimeMillis()) / 1000L;
        if (remainingSec <= 0) {
            // 已过期，无需黑名单
            log.debug("[Auth] logout with expired token userId={}, skip blacklist", userId);
            return;
        }
        String key = BLACKLIST_PREFIX + tokenHash(refreshToken);
        stringRedisTemplate.opsForValue().set(key, "1", remainingSec, TimeUnit.SECONDS);
        log.info("[Auth] refresh token blacklisted userId={}, ttlSec={}", userId, remainingSec);
    }

    /* ============================================================
     * 私有工具
     * ============================================================ */

    /** 取 refresh token 的 MD5 前 16 位作为黑名单 hash（不存完整 token） */
    private String tokenHash(String refreshToken) {
        return DigestUtils.md5DigestAsHex(
                refreshToken.getBytes(StandardCharsets.UTF_8)).substring(0, BLACKLIST_HASH_LEN);
    }

    /** 判断 refresh token 是否已被黑名单吊销 */
    private boolean isBlacklisted(String refreshToken) {
        String key = BLACKLIST_PREFIX + tokenHash(refreshToken);
        return Boolean.TRUE.equals(stringRedisTemplate.hasKey(key));
    }

    @Override
    public UserProfileVO getProfile(Long userId) {
        // 优先从 Redis 缓存读取，减少 DB 查询
        JSONObject cached = userCacheService.getUserProfile(userId);
        if (cached != null) {
            return toProfileVOFromCache(cached);
        }
        // 缓存未命中，查库
        UserEntity u = userService.findById(userId);
        if (u == null) {
            throw BizException.of(1005, "用户不存在");
        }
        return toProfileVO(u);
    }

    /* ============================================================
     * 私有转换（Entity → VO，剥离 password 等敏感字段）
     * ============================================================ */

    private LoginVO toLoginVO(UserEntity u) {
        LoginVO vo = new LoginVO();
        vo.setAccessToken(jwtUtil.generateAccessToken(u.getId(), u.getUsername()));
        vo.setRefreshToken(jwtUtil.generateRefreshToken(u.getId(), u.getUsername()));
        vo.setUserId(u.getId());
        vo.setUsername(u.getUsername());
        vo.setNickname(u.getNickname());
        vo.setAvatar(u.getAvatar());
        return vo;
    }

    private UserProfileVO toProfileVOFromCache(JSONObject cached) {
        UserProfileVO vo = new UserProfileVO();
        vo.setId(cached.getLong("id"));
        vo.setUsername(cached.getString("username"));
        vo.setNickname(cached.getString("nickname"));
        vo.setAvatar(cached.getString("avatar"));
        vo.setEmail(cached.getString("email"));
        vo.setPhone(cached.getString("phone"));
        vo.setStatus(cached.getInteger("status"));
        return vo;
    }

    private UserProfileVO toProfileVO(UserEntity u) {
        UserProfileVO vo = new UserProfileVO();
        vo.setId(u.getId());
        vo.setUsername(u.getUsername());
        vo.setNickname(u.getNickname());
        vo.setAvatar(u.getAvatar());
        vo.setEmail(u.getEmail());
        vo.setPhone(u.getPhone());
        vo.setStatus(u.getStatus());
        return vo;
    }
}
