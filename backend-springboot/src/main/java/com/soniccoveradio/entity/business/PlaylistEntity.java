package com.soniccoveradio.entity.business;

import com.baomidou.mybatisplus.annotation.IdType;
import com.baomidou.mybatisplus.annotation.TableId;
import com.baomidou.mybatisplus.annotation.TableName;
import lombok.Data;

import java.time.LocalDateTime;

/**
 * 歌单表实体（对应 sql/base_init.sql 中的 playlist 表）
 */
@Data
@TableName("playlist")
public class PlaylistEntity {

    @TableId(type = IdType.AUTO)
    private Long id;

    private String name;

    private String cover;

    private String description;

    /** 创建者 user.id */
    private Long creatorId;

    /** 0 用户自建 / 1 官方 */
    private Integer isOfficial;

    /** 网易云特殊类型（如红心歌单） */
    private Integer specialType;

    /** local / netease */
    private String source;

    /** 源平台歌单 ID */
    private String sourceId;

    private Integer trackCount;

    private LocalDateTime createTime;

    private LocalDateTime updateTime;
}
