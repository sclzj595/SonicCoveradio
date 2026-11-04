package com.soniccoveradio.service.netease;

import com.alibaba.fastjson2.JSONObject;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.data.redis.core.RedisTemplate;
import org.springframework.stereotype.Service;

import java.util.UUID;
import java.util.concurrent.TimeUnit;

/**
 * 网易云扫码登录 Redis 会话管理服务
 *
 * <p>存储结构（Redis Key = "soniccoveradio:qr:session:{unikey}"）：
 * <pre>
 * {
 *   "unikey": "xxx",
 *   "sessionId": "uuid",
 *   "platformUserId": 123,
 *   "createTime": 1719000000,
 *   "status": "waiting" / "scanned" / "confirmed" / "expired"
 * }
 * </pre>
 *
 * <p>会话生命周期 5 分钟，超时自动删除。
 */
@Slf4j
@Service
@RequiredArgsConstructor
public class QrSessionService {

    private static final String QR_SESSION_PREFIX = "soniccoveradio:qr:session:";
    private static final long QR_SESSION_TTL_SECONDS = 300; // 5 分钟

    private final RedisTemplate<String, Object> redisTemplate;

    /**
     * 创建扫码会话
     *
     * @param platformUserId 平台用户 ID
     * @param unikey         网易云 unikey
     * @return 会话 JSON（含 sessionId, unikey, qrUrl, qrImg）
     */
    public JSONObject createSession(Long platformUserId, String unikey) {
        String sessionId = UUID.randomUUID().toString().replace("-", "");
        long now = System.currentTimeMillis() / 1000;

        JSONObject session = new JSONObject();
        session.put("unikey", unikey);
        session.put("sessionId", sessionId);
        session.put("platformUserId", platformUserId);
        session.put("createTime", now);
        session.put("status", "waiting");

        String redisKey = QR_SESSION_PREFIX + unikey;
        redisTemplate.opsForValue().set(redisKey, session, QR_SESSION_TTL_SECONDS, TimeUnit.SECONDS);
        log.info("[QrSession] created session unikey={} userId={} sessionId={}", unikey, platformUserId, sessionId);

        return session;
    }

    /**
     * 查询会话状态（用于 /qr/check 前置校验）
     *
     * @param unikey 网易云 unikey
     * @return 会话 JSON，会话不存在或已过期返回 null
     */
    public JSONObject getSession(String unikey) {
        String redisKey = QR_SESSION_PREFIX + unikey;
        Object val = redisTemplate.opsForValue().get(redisKey);
        if (val instanceof JSONObject) {
            return (JSONObject) val;
        }
        if (val == null) {
            log.debug("[QrSession] session not found or expired unikey={}", unikey);
        }
        return null;
    }

    /**
     * 更新会话状态
     */
    public void updateStatus(String unikey, String status) {
        String redisKey = QR_SESSION_PREFIX + unikey;
        JSONObject session = getSession(unikey);
        if (session != null) {
            session.put("status", status);
            // 获取剩余 TTL，保持原有过期策略
            Long remain = redisTemplate.getExpire(redisKey, TimeUnit.SECONDS);
            if (remain != null && remain > 0) {
                redisTemplate.opsForValue().set(redisKey, session, remain, TimeUnit.SECONDS);
            } else {
                redisTemplate.opsForValue().set(redisKey, session, QR_SESSION_TTL_SECONDS, TimeUnit.SECONDS);
            }
        }
    }

    /**
     * 删除会话（扫码成功后清理）
     */
    public void deleteSession(String unikey) {
        String redisKey = QR_SESSION_PREFIX + unikey;
        redisTemplate.delete(redisKey);
        log.debug("[QrSession] deleted session unikey={}", unikey);
    }

    /**
     * 检查会话是否有效
     *
     * @return true 如果会话存在且未过期
     */
    public boolean isSessionValid(String unikey) {
        return getSession(unikey) != null;
    }
}
