package com.soniccoveradio.service.impl.netease;

import com.alibaba.fastjson2.JSONObject;
import com.soniccoveradio.core.common.util.QrCodeUtil;
import com.soniccoveradio.core.facade.NeteaseApiFacade;
import com.soniccoveradio.service.netease.NeteaseBindService;
import com.soniccoveradio.service.netease.NeteaseService;
import com.soniccoveradio.service.netease.QrSessionService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Service;

import java.util.UUID;

@Slf4j
@Service
@RequiredArgsConstructor
public class NeteaseServiceImpl implements NeteaseService {

    private final NeteaseApiFacade facade;
    private final NeteaseBindService bindService;
    private final QrSessionService qrSessionService;

    @Override
    public JSONObject qrKey(Long platformUserId) {
        try {
            return facade.qrKey(platformUserId);
        } catch (Exception e) {
            log.warn("[NeteaseService] qrKey from node failed, using local UUID: {}", e.getMessage());
            String localKey = "local_" + UUID.randomUUID().toString().replace("-", "");
            JSONObject fallback = new JSONObject();
            fallback.put("unikey", localKey);
            return fallback;
        }
    }

    @Override
    public JSONObject qrCreate(Long platformUserId) {
        Long effectiveUserId = (platformUserId != null && platformUserId > 0) ? platformUserId : 0L;

        JSONObject data;
        String unikey = null;
        String qrUrl = null;
        String qrImg = null;

        try {
            data = facade.qrCreate(effectiveUserId);
            unikey = data.getString("unikey");
            qrUrl = data.getString("qrUrl");
            qrImg = data.getString("qrImg");
        } catch (Exception e) {
            log.warn("[NeteaseService] qrCreate from node failed: {}", e.getMessage());
            data = null;
        }

        if (unikey == null || unikey.isEmpty()) {
            log.warn("[NeteaseService] qrCreate: unikey missing, using local fallback");
            String localKey = "local_" + java.util.UUID.randomUUID().toString().replace("-", "");
            unikey = localKey;
            qrUrl = "https://music.163.com/login?key=" + unikey;
        }

        if (qrImg == null || qrImg.isEmpty()) {
            log.info("[NeteaseService] qrCreate: qrImg missing, generating locally");
            qrImg = QrCodeUtil.generateBase64Qr(qrUrl);
            if (qrImg == null) {
                throw new IllegalStateException("Failed to generate QR code locally");
            }
        }

        try {
            qrSessionService.createSession(effectiveUserId, unikey);
        } catch (Exception e) {
            log.warn("[NeteaseService] qrSession create failed (Redis may be down), continuing without session: {}", e.getMessage());
        }

        JSONObject result = new JSONObject();
        result.put("unikey", unikey);
        result.put("qrUrl", qrUrl);
        result.put("qrImg", qrImg);
        result.put("platformUserId", effectiveUserId);
        log.info("[NeteaseService] qrCreate success unikey={} userId={} qrImgGenerated={}",
                unikey, effectiveUserId, data == null || data.getString("qrImg") == null);
        return result;
    }

    @Override
    public JSONObject qrCheck(String unikey, Long platformUserId) {
        boolean sessionValid;
        try {
            sessionValid = qrSessionService.isSessionValid(unikey);
        } catch (Exception e) {
            log.warn("[NeteaseService] qrCheck session lookup failed (Redis may be down), treating as valid: {}", e.getMessage());
            sessionValid = true;
        }
        if (!sessionValid) {
            JSONObject expired = new JSONObject();
            expired.put("code", 4004);
            expired.put("message", "QR session expired or not found");
            log.debug("[NeteaseService] qrCheck session invalid unikey={}", unikey);
            return expired;
        }

        Long effectiveUserId = platformUserId;

        try {
            JSONObject data = facade.qrCheck(effectiveUserId, unikey);
            int code = data.getIntValue("code");

            if (code == 803 && data.getBooleanValue("bound")) {
                Long neteaseUid = data.getLong("neteaseUid");
                String nickname = data.getString("nickname");
                String avatar = data.getString("avatar");
                String vipLevel = data.getString("vipLevel");
                try {
                    bindService.upsertBind(effectiveUserId, neteaseUid, nickname, avatar, vipLevel);
                    log.info("[NeteaseService] bind persisted userId={} neteaseUid={}", effectiveUserId, neteaseUid);
                } catch (Exception e) {
                    log.error("[NeteaseService] bind persist failed userId={} neteaseUid={}", effectiveUserId, neteaseUid, e);
                }
                qrSessionService.deleteSession(unikey);
            }

            if (code == 800) {
                qrSessionService.deleteSession(unikey);
            }

            return data;
        } catch (Exception e) {
            log.warn("[NeteaseService] qrCheck from node failed unikey={}: {}", unikey, e.getMessage());
            JSONObject fallback = new JSONObject();
            fallback.put("code", 800);
            fallback.put("message", "QR service temporarily unavailable");
            return fallback;
        }
    }

    @Override
    public JSONObject search(Long platformUserId, String keywords, Integer limit) {
        return facade.search(platformUserId, keywords, limit);
    }

    @Override
    public JSONObject hotSearch(Long platformUserId) {
        return facade.hotSearch(platformUserId);
    }

    @Override
    public JSONObject songUrl(Long platformUserId, Long songId, String quality) {
        return facade.songUrl(platformUserId, songId, quality);
    }

    @Override
    public JSONObject lyric(Long platformUserId, Long songId) {
        return facade.lyric(platformUserId, songId);
    }

    @Override
    public JSONObject playlistUser(Long platformUserId) {
        return facade.playlistUser(platformUserId);
    }

    @Override
    public JSONObject playlistTracks(Long platformUserId, Long playlistId) {
        return facade.playlistTracks(platformUserId, playlistId);
    }

    @Override
    public JSONObject bindStatus(Long platformUserId) {
        JSONObject data = facade.bindStatus(platformUserId);
        boolean expired = data.getBooleanValue("expired");
        if (expired) {
            try {
                bindService.markUnbind(platformUserId);
                log.info("[NeteaseService] cookie expired, markUnbind userId={}", platformUserId);
            } catch (Exception e) {
                log.error("[NeteaseService] markUnbind failed userId={}", platformUserId, e);
            }
        }
        return data;
    }

    @Override
    public JSONObject bindUnbind(Long platformUserId) {
        JSONObject data = facade.bindUnbind(platformUserId);
        try {
            bindService.markUnbind(platformUserId);
            log.info("[NeteaseService] unbind persisted userId={}", platformUserId);
        } catch (Exception e) {
            log.error("[NeteaseService] unbind persist failed userId={}", platformUserId, e);
        }
        return data;
    }

    // ============================================================
    // 推荐/发现 ——— (新增，直接透传 Facade)
    // ============================================================

    @Override
    public JSONObject recommendHome(Long platformUserId) {
        return facade.recommendHome(platformUserId);
    }

    @Override
    public JSONObject recommendDaily(Long platformUserId) {
        return facade.recommendDaily(platformUserId);
    }

    @Override
    public JSONObject recommendSimilar(Long songId, Integer limit) {
        return facade.recommendSimilar(songId, limit);
    }

    @Override
    public JSONObject recommendSimiPlaylist(Long playlistId, Integer limit) {
        return facade.recommendSimiPlaylist(playlistId, limit);
    }

    @Override
    public JSONObject recommendToplist() {
        return facade.recommendToplist();
    }

    @Override
    public JSONObject recommendToplistDetail(Long toplistId) {
        return facade.recommendToplistDetail(toplistId);
    }

    @Override
    public JSONObject recommendCategories() {
        return facade.recommendCategories();
    }
}