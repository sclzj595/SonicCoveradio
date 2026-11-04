package com.soniccoveradio.entity.netease;

import com.baomidou.mybatisplus.annotation.FieldFill;
import com.baomidou.mybatisplus.annotation.IdType;
import com.baomidou.mybatisplus.annotation.TableField;
import com.baomidou.mybatisplus.annotation.TableId;
import com.baomidou.mybatisplus.annotation.TableLogic;
import com.baomidou.mybatisplus.annotation.TableName;
import lombok.Data;

import java.time.LocalDateTime;

/**
 * 用户网易云绑定表实体（对应 sql/netease_extend.sql 中的 user_netease_bind 表）
 *
 * <p>注意：Cookie 明文不存表，只存 cookie_cache_key 指向 Redis，由 Node 中间层管理。
 */
@Data
@TableName("user_netease_bind")
public class UserNeteaseBindEntity {

    @TableId(type = IdType.AUTO)
    private Long id;

    /** 平台用户 user.id */
    private Long userId;

    /** 网易云用户 UID */
    private Long neteaseUid;

    /** 网易云昵称（冗余展示用） */
    private String neteaseNickname;

    /** 网易云头像 */
    private String neteaseAvatar;

    /** none / vip / svip */
    private String vipLevel;

    /** Redis 中 Cookie 的 key（实际由 Node 中间层管理，这里仅冗余以便审计） */
    private String cookieCacheKey;

    /** 绑定时间 */
    private LocalDateTime bindTime;

    /** 最后同步歌单时间 */
    private LocalDateTime lastSyncTime;

    /** success / failed / running */
    private String lastSyncStatus;

    /** 解绑时间 */
    private LocalDateTime unbindTime;

    /**
     * 1 已绑定 / 0 已解绑
     * <p>注意：与 MyBatis-Plus 全局逻辑删除字段 isDeleted 不同，这里 status 是业务字段，
     * 不挂 @TableLogic，避免与全局逻辑删除冲突
     */
    private Integer status;

    @TableField(fill = FieldFill.INSERT)
    private LocalDateTime createTime;

    @TableField(fill = FieldFill.INSERT_UPDATE)
    private LocalDateTime updateTime;
}
