package com.soniccoveradio.entity.business;

import com.baomidou.mybatisplus.annotation.IdType;
import com.baomidou.mybatisplus.annotation.TableId;
import com.baomidou.mybatisplus.annotation.TableName;
import lombok.Data;

import java.time.LocalDateTime;

/**
 * 歌曲表实体（对应 sql/base_init.sql 中的 music 表）
 *
 * <p>{@code source} 字段决定走哪个 {@link com.soniccoveradio.core.strategy.MusicSourceStrategy}：
 * <ul>
 *   <li>{@code minio} —— 自有 MinIO 音源（audio_url 直接可播）</li>
 *   <li>{@code netease} —— 网易云代理（需调 Node 中间层动态获取播放 URL）</li>
 * </ul>
 */
@Data
@TableName("music")
public class MusicEntity {

    @TableId(type = IdType.AUTO)
    private Long id;

    private String name;

    private String artist;

    private Long artistId;

    private String album;

    private String cover;

    /** 时长（毫秒） */
    private Integer duration;

    /** 0 免费 / 1 VIP / 4 数字专辑 */
    private Integer fee;

    /** netease / minio / qq */
    private String source;

    /** 源平台歌曲 ID（网易云 songId 等） */
    private String sourceId;

    /** 自有 MinIO 音源地址（source=minio 时使用） */
    private String audioUrl;

    /** LRC 歌词缓存 */
    private String lyric;

    private LocalDateTime createTime;

    private LocalDateTime updateTime;
}
