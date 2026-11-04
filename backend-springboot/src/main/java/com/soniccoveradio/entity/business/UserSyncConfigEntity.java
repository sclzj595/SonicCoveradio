package com.soniccoveradio.entity.business;

import com.baomidou.mybatisplus.annotation.*;
import lombok.Data;

import java.time.LocalDateTime;

/**
 * 用户同步配置实体
 *
 * <p>对应表: user_sync_config
 * <p>每个用户一条记录，存储同步项开关状态
 */
@Data
@TableName("user_sync_config")
public class UserSyncConfigEntity {

    @TableId(type = IdType.AUTO)
    private Long id;

    private Long userId;

    /** 全局同步开关：1-开 / 0-关 */
    private Integer syncEnabled;

    /** 歌单同步 */
    private Integer syncPlaylist;

    /** 红心/收藏同步 */
    private Integer syncLikes;

    /** 播放历史同步 */
    private Integer syncHistory;

    /** 播放进度同步 */
    private Integer syncProgress;

    /** 偏好设置同步 */
    private Integer syncPreferences;

    @TableField(fill = FieldFill.INSERT_UPDATE)
    private LocalDateTime updateTime;
}
