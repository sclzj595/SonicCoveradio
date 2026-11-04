package com.soniccoveradio.core.cache;

import com.soniccoveradio.dto.vo.PlaySyncStateVO;
import com.fasterxml.jackson.core.JsonProcessingException;
import com.fasterxml.jackson.databind.ObjectMapper;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.boot.autoconfigure.condition.ConditionalOnProperty;
import org.springframework.data.redis.core.RedisTemplate;
import org.springframework.stereotype.Component;

import java.util.concurrent.TimeUnit;

@Slf4j
@Component
@RequiredArgsConstructor
@ConditionalOnProperty(name = "vibemusic.play-sync.cache.enabled", havingValue = "true")
public class RedisPlaySyncCache implements PlaySyncCache {

    private final RedisTemplate<String, String> redisTemplate;
    private final ObjectMapper objectMapper;
    private static final String KEY_PREFIX = "playsync:";
    private static final long TTL_SECONDS = 30;

    @Override
    public PlaySyncStateVO get(Long userId) {
        try {
            String cached = redisTemplate.opsForValue().get(KEY_PREFIX + userId);
            if (cached == null) {
                return null;
            }
            return objectMapper.readValue(cached, PlaySyncStateVO.class);
        } catch (JsonProcessingException e) {
            log.warn("[PlaySyncCache] JSON parse failed: {}", e.getMessage());
            evict(userId);
            return null;
        } catch (Exception e) {
            log.warn("[PlaySyncCache] Redis get failed, fallback to MySQL: {}", e.getMessage());
            return null;
        }
    }

    @Override
    public void put(Long userId, PlaySyncStateVO vo) {
        try {
            String json = objectMapper.writeValueAsString(vo);
            redisTemplate.opsForValue().set(KEY_PREFIX + userId, json, TTL_SECONDS, TimeUnit.SECONDS);
        } catch (JsonProcessingException e) {
            log.warn("[PlaySyncCache] JSON serialize failed: {}", e.getMessage());
        } catch (Exception e) {
            log.warn("[PlaySyncCache] Redis put failed: {}", e.getMessage());
        }
    }

    @Override
    public void evict(Long userId) {
        try {
            redisTemplate.delete(KEY_PREFIX + userId);
        } catch (Exception e) {
            log.warn("[PlaySyncCache] Redis evict failed: {}", e.getMessage());
        }
    }
}
