package com.soniccoveradio.core.strategy;

import com.soniccoveradio.dto.vo.PlayUrlVO;
import com.soniccoveradio.entity.business.MusicEntity;
import lombok.extern.slf4j.Slf4j;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.stereotype.Component;

/**
 * 自有 MinIO 音源策略
 *
 * <p>对应 {@code music.source='minio'} 的歌曲：
 * <ul>
 *   <li>{@code audio_url} 已是完整 URL（含 MinIO 公网域名） → 直接返回</li>
 *   <li>{@code audio_url} 仅是 object key（如 {@code musics/xxx.mp3}） → 拼 public-base-url + key</li>
 * </ul>
 *
 * <p>无需 platformUserId，可传 null。
 */
@Slf4j
@Component
public class LocalMinIoStrategy implements MusicSourceStrategy {

    @Value("${vibemusic.minio.public-base-url}")
    private String publicBaseUrl;

    @Override
    public String getSource() {
        return "minio";
    }

    @Override
    public boolean supports(MusicEntity music) {
        return music != null && "minio".equalsIgnoreCase(music.getSource());
    }

    @Override
    public PlayUrlVO resolve(MusicEntity music, Long platformUserId) {
        if (music == null || music.getAudioUrl() == null) {
            throw new IllegalArgumentException("minio music missing audio_url");
        }
        String url = music.getAudioUrl();
        if (!url.startsWith("http://") && !url.startsWith("https://")) {
            // 当作 object key，拼上 MinIO 公网域名
            String base = publicBaseUrl.endsWith("/")
                    ? publicBaseUrl.substring(0, publicBaseUrl.length() - 1)
                    : publicBaseUrl;
            String key = url.startsWith("/") ? url : "/" + url;
            url = base + key;
        }
        PlayUrlVO vo = new PlayUrlVO();
        vo.setMusicId(music.getId());
        vo.setSource("minio");
        vo.setUrl(url);
        vo.setTrial(false);
        vo.setTag("free");
        log.debug("[MinIoStrategy] musicId={} url={}", music.getId(), url);
        return vo;
    }
}
