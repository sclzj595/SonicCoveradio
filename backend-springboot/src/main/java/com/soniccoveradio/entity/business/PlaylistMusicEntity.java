package com.soniccoveradio.entity.business;

import com.baomidou.mybatisplus.annotation.IdType;
import com.baomidou.mybatisplus.annotation.TableId;
import com.baomidou.mybatisplus.annotation.TableName;
import lombok.Data;

import java.time.LocalDateTime;

/**
 * 歌单歌曲关联表实体（对应 sql/base_init.sql 中的 playlist_music 表）
 *
 * <p>复合唯一键：(playlist_id, music_id)
 */
@Data
@TableName("playlist_music")
public class PlaylistMusicEntity {

    @TableId(type = IdType.AUTO)
    private Long id;

    private Long playlistId;

    private Long musicId;

    /** 序号 */
    private Integer sort;

    /** 入库时间（对应表 add_time 字段，MyBatis-Plus 自动驼峰转下划线） */
    private LocalDateTime addTime;
}
