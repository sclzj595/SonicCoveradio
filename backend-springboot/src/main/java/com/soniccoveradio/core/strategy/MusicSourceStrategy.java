package com.soniccoveradio.core.strategy;

import com.soniccoveradio.dto.vo.PlayUrlVO;
import com.soniccoveradio.entity.business.MusicEntity;

/**
 * 音源获取策略（策略模式，对应项目结构 core/strategy/MusicSourceStrategy.java）
 *
 * <p>双源策略：
 * <ul>
 *   <li>{@link LocalMinIoStrategy} —— 自有 MinIO 音源，直接返回 audio_url</li>
 *   <li>{@link NeteaseProxyStrategy} —— 网易云代理，调 Node 中间层拿动态 URL</li>
 * </ul>
 *
 * <p>由 {@link com.soniccoveradio.core.strategy.MusicSourceFactory} 按 {@code music.source} 字段分发。
 *
 * <p>新增音源（QQ 音乐等）只需新增实现 + 注册到 Factory。
 */
public interface MusicSourceStrategy {

    /** 策略标识，对应 MusicEntity.source 字段 */
    String getSource();

    /** 该策略是否支持此歌曲 */
    boolean supports(MusicEntity music);

    /**
     * 解析播放地址
     *
     * @param music          歌曲实体
     * @param platformUserId 当前用户 ID（网易云代理需要；MinIO 不需要，可传 null）
     */
    PlayUrlVO resolve(MusicEntity music, Long platformUserId);
}
