package com.soniccoveradio.service.user;

import com.alibaba.fastjson2.JSONObject;
import com.soniccoveradio.entity.business.UserEntity;
import com.soniccoveradio.mapper.business.UserMapper;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.data.redis.core.RedisTemplate;
import org.springframework.stereotype.Service;

import java.util.concurrent.TimeUnit;

/**
 * 用户信息 Redis 缓存服务
 *
 * <p>缓存用户 Profile，避免高频查库（每次请求都需验证 JWT 对应的用户有效性）。
 * <p>缓存策略：写入后 30 分钟过期，读取时自动续期。
 * <p>Key 格式：{@code soniccoveradio:user:profile:{userId}}
 */
@Slf4j
@Service
@RequiredArgsConstructor
public class UserCacheService {

    private static final String USER_PROFILE_PREFIX = "soniccoveradio:user:profile:";
    private static final long CACHE_TTL_MINUTES = 30;

    private final RedisTemplate<String, Object> redisTemplate;
    private final UserMapper userMapper;

    /**
     * 从缓存获取用户信息，缓存未命中则查库并回写
     */
    public JSONObject getUserProfile(Long userId) {
        if (userId == null) return null;
        String key = USER_PROFILE_PREFIX + userId;
        Object cached = redisTemplate.opsForValue().get(key);
        if (cached instanceof JSONObject) {
            log.debug("[UserCache] hit userId={}", userId);
            // 读后自动续期
            redisTemplate.expire(key, CACHE_TTL_MINUTES, TimeUnit.MINUTES);
            return (JSONObject) cached;
        }
        // 查库
        UserEntity user = userMapper.selectById(userId);
        if (user == null) return null;
        JSONObject profile = toProfileJson(user);
        // 写缓存
        redisTemplate.opsForValue().set(key, profile, CACHE_TTL_MINUTES, TimeUnit.MINUTES);
        log.debug("[UserCache] miss -> db -> cached userId={}", userId);
        return profile;
    }

    /**
     * 更新缓存（用户信息变更时调用，如绑定网易云等）
     */
    public void refreshCache(Long userId) {
        if (userId == null) return;
        String key = USER_PROFILE_PREFIX + userId;
        UserEntity user = userMapper.selectById(userId);
        if (user != null) {
            JSONObject profile = toProfileJson(user);
            redisTemplate.opsForValue().set(key, profile, CACHE_TTL_MINUTES, TimeUnit.MINUTES);
            log.debug("[UserCache] refreshed userId={}", userId);
        }
    }

    /**
     * 删除缓存（用户注销/删除时调用）
     */
    public void evictCache(Long userId) {
        if (userId == null) return;
        String key = USER_PROFILE_PREFIX + userId;
        redisTemplate.delete(key);
        log.debug("[UserCache] evicted userId={}", userId);
    }

    /**
     * 用户登录时写入缓存
     */
    public void cacheOnLogin(UserEntity user) {
        if (user == null || user.getId() == null) return;
        String key = USER_PROFILE_PREFIX + user.getId();
        JSONObject profile = toProfileJson(user);
        redisTemplate.opsForValue().set(key, profile, CACHE_TTL_MINUTES, TimeUnit.MINUTES);
        log.debug("[UserCache] cached on login userId={}", user.getId());
    }

    private JSONObject toProfileJson(UserEntity user) {
        JSONObject json = new JSONObject();
        json.put("id", user.getId());
        json.put("username", user.getUsername());
        json.put("nickname", user.getNickname());
        json.put("avatar", user.getAvatar());
        json.put("email", user.getEmail());
        json.put("phone", user.getPhone());
        json.put("status", user.getStatus());
        return json;
    }
}
