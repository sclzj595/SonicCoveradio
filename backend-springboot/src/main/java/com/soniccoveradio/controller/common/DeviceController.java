package com.soniccoveradio.controller.common;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.data.redis.core.RedisTemplate;
import org.springframework.web.bind.annotation.*;

import java.util.*;
import java.util.concurrent.TimeUnit;

/**
 * 设备管理控制器
 *
 * <p>Redis Hash: devices:{userId} → { deviceId → { deviceName, lastSeen, platform } }
 * TTL 7 天（设备超时自动过期）
 */
@Slf4j
@RestController
@RequestMapping("/device")
@RequiredArgsConstructor
public class DeviceController {

    private static final String PREFIX = "devices:";
    private static final long TTL_DAYS = 7;

    private final RedisTemplate<String, Object> redisTemplate;

    /**
     * 上报/更新设备信息（登录时调用）
     */
    @PostMapping("/report")
    public Result<Void> report(@RequestBody Map<String, Object> body,
                               @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        String deviceId = String.valueOf(body.getOrDefault("deviceId", ""));
        String deviceName = String.valueOf(body.getOrDefault("deviceName", ""));
        String platform = String.valueOf(body.getOrDefault("platform", "qt"));

        if (deviceId.isEmpty()) {
            return Result.fail(400, "deviceId required");
        }

        Map<String, Object> info = new HashMap<>();
        info.put("deviceName", deviceName);
        info.put("platform", platform);
        info.put("lastSeen", String.valueOf(System.currentTimeMillis() / 1000));

        String key = PREFIX + uid;
        redisTemplate.opsForHash().put(key, deviceId, info);
        redisTemplate.expire(key, TTL_DAYS, TimeUnit.DAYS);

        log.info("[Device] report userId={} deviceId={} deviceName={} platform={}",
                uid, deviceId, deviceName, platform);
        return Result.ok(null);
    }

    /**
     * 获取用户所有注册设备
     */
    @GetMapping("/list")
    @SuppressWarnings("unchecked")
    public Result<List<Map<String, Object>>> list(
            @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        String key = PREFIX + uid;

        Map<Object, Object> raw = redisTemplate.opsForHash().entries(key);
        List<Map<String, Object>> devices = new ArrayList<>();

        for (Map.Entry<Object, Object> e : raw.entrySet()) {
            String devId = String.valueOf(e.getKey());
            Map<String, Object> info = new HashMap<>();
            if (e.getValue() instanceof Map) {
                Map<String, Object> v = (Map<String, Object>) e.getValue();
                info.putAll(v);
            }
            info.put("deviceId", devId);
            devices.add(info);
        }

        return Result.ok(devices);
    }

    /**
     * 删除设备（下线/重命名）
     */
    @DeleteMapping("/{deviceId}")
    public Result<Void> delete(@PathVariable String deviceId,
                               @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        String key = PREFIX + uid;
        redisTemplate.opsForHash().delete(key, deviceId);
        log.info("[Device] deleted userId={} deviceId={}", uid, deviceId);
        return Result.ok(null);
    }
}
