package com.soniccoveradio.dto.vo;

import lombok.Data;

/**
 * 统一播放地址 VO（双源策略输出）
 *
 * <p>由 {@link com.soniccoveradio.core.strategy.MusicSourceStrategy#resolve} 产出，
 * 控制层直接包装成 {@link com.soniccoveradio.common.result.Result} 返回前端。
 */
@Data
public class PlayUrlVO {

    /** 平台 music.id */
    private Long musicId;

    /** 音源标识：minio / netease */
    private String source;

    /** 实际播放 URL（前端 <audio>/<video> src 直接用） */
    private String url;

    /** 比特率（bps） */
    private Integer br;

    /** 文件类型：mp3 / flac / m4a 等 */
    private String type;

    /** 文件大小（字节） */
    private Long size;

    /** 是否试听片段（true 时 length 通常 ≤ 30s） */
    private Boolean trial;

    /** 音质等级（仅网易云有意义：standard / exhigh / lossless / hires 等） */
    private String level;

    /** 兜底来源标记（如 free / vip / trial） */
    private String tag;

    /**
     * 播放失败/无URL原因（url为null时填充）
     * <p>可选值：vip_required / no_license / region_blocked / unknown
     */
    private String reason;
}
