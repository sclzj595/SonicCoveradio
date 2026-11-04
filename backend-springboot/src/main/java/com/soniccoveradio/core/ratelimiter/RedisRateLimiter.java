package com.soniccoveradio.core.ratelimiter;

import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.data.redis.core.RedisTemplate;
import org.springframework.stereotype.Component;

import java.util.concurrent.TimeUnit;

@Slf4j
@Component
@RequiredArgsConstructor
public class RedisRateLimiter {

    private final RedisTemplate<String, String> redisTemplate;

    private static final long DEFAULT_LIMIT = 30;
    private static final long DEFAULT_WINDOW_SECONDS = 60;

    public boolean tryAcquire(String key) {
        return tryAcquire(key, DEFAULT_LIMIT, DEFAULT_WINDOW_SECONDS);
    }

    public boolean tryAcquire(String key, long limit, long windowSeconds) {
        try {
            String redisKey = "rate:" + key;
            Long current = redisTemplate.opsForValue().increment(redisKey);
            if (current == null) {
                return true;
            }
            if (current == 1) {
                redisTemplate.expire(redisKey, windowSeconds, TimeUnit.SECONDS);
            }
            boolean allowed = current <= limit;
            if (!allowed) {
                log.debug("[RateLimiter] rate limit exceeded key={} current={} limit={}", key, current, limit);
            }
            return allowed;
        } catch (Exception e) {
            log.warn("[RateLimiter] Redis error, allowing request: {}", e.getMessage());
            return true;
        }
    }
}
