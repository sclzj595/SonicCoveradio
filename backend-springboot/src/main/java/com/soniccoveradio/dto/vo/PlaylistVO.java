package com.soniccoveradio.dto.vo;

import lombok.Data;

/**
 * 歌单统一 VO
 *   对齐 Node mapper/PlaylistMapper.js 的 Domain 格式
 *   三端统一消费，避免各端重复转换
 */
@Data
public class PlaylistVO {

    private Long id;
    private String name;
    private String cover;
    private Integer trackCount;
    private Long playCount;
    private String creator;
    private Long creatorId;
    private String tag;
    private String description;
    private Boolean highQuality;
    private String source;      // "netease" / "local"
    private String provider;    // "netease"

    // —— 原有字段（PlaylistServiceImpl 在用） ——
    private Boolean isOfficial;
    private String createTime;

    // —— 排行榜专用 ——
    private String updateFrequency;
}

