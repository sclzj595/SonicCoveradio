package com.soniccoveradio.core.strategy;

import com.alibaba.fastjson2.JSONObject;
import com.soniccoveradio.dto.vo.PlayUrlVO;
import com.soniccoveradio.core.facade.NeteaseApiFacade;
import com.soniccoveradio.entity.business.MusicEntity;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Component;

/**
 * 网易云代理音源策略
 *
 * <p>对应 {@code music.source='netease'} 的歌曲：通过 {@link NeteaseApiFacade#songUrl}
 * 调用 Node 中间层动态获取播放 URL。
 *
 * <p>必须传 platformUserId，由 Node 端根据 Redis 中的 Cookie 决定返回 VIP / 试听 / 完整 URL。
 */
@Slf4j
@Component
@RequiredArgsConstructor
public class NeteaseProxyStrategy implements MusicSourceStrategy {

    private final NeteaseApiFacade facade;

    @Override
    public String getSource() {
        return "netease";
    }

    @Override
    public boolean supports(MusicEntity music) {
        return music != null && "netease".equalsIgnoreCase(music.getSource());
    }

    @Override
    public PlayUrlVO resolve(MusicEntity music, Long platformUserId) {
        if (platformUserId == null) {
            throw new IllegalArgumentException("netease source requires platformUserId");
        }
        if (music == null || music.getSourceId() == null) {
            throw new IllegalArgumentException("netease music missing sourceId");
        }
        // quality 留空 → Node 端按用户 VIP 等级自动探测最优音质（song_url_v1 逐级探测）
        JSONObject data = facade.songUrl(platformUserId, music.getSourceId(), null);

        PlayUrlVO vo = new PlayUrlVO();
        vo.setMusicId(music.getId());
        vo.setSource("netease");
        vo.setUrl(data.getString("url"));
        vo.setBr(data.getInteger("br"));
        vo.setType(data.getString("type"));
        vo.setSize(data.getLong("size"));
        vo.setLevel(data.getString("level"));

        // Node 层 resolveSongUrl 已返回 trial(boolean) + playable(boolean) + reason
        // 直接透传 Node 层的判定结果，不重复解析 freeTrialInfo
        boolean isTrial = data.getBooleanValue("trial");
        boolean playable = data.getBooleanValue("playable");
        vo.setTrial(isTrial);

        // 优先用 Node 层返回的 reason（url_unavailable 等）
        String nodeReason = data.getString("reason");
        if (nodeReason != null && !nodeReason.isEmpty() && vo.getUrl() == null) {
            vo.setReason(nodeReason);
        }

        Integer fee = music.getFee();
        if (isTrial) {
            vo.setTag("trial");
            if (vo.getReason() == null) vo.setReason("trial_only");
        } else if (fee != null && (fee == 1 || fee == 4)) {
            vo.setTag("vip");
            // VIP 歌曲：登录了 VIP 账号 → url 不为 null（Node 层用 cookie 调 song_url_v1 返回完整 URL）
            // url 为 null 说明 VIP 权限不足或未绑定网易云
            if (vo.getUrl() == null && vo.getReason() == null) {
                vo.setReason(fee == 4 ? "digital_album_required" : "vip_required");
            }
        } else {
            vo.setTag("free");
            if (vo.getUrl() == null && vo.getReason() == null) {
                vo.setReason("no_license");
            }
        }

        log.debug("[NeteaseStrategy] musicId={} sourceId={} level={} trial={} playable={} url={} reason={}",
                music.getId(), music.getSourceId(), vo.getLevel(), isTrial, playable,
                vo.getUrl() == null ? "null" : vo.getUrl().substring(0, Math.min(60, vo.getUrl().length())),
                vo.getReason());
        return vo;
    }
}
