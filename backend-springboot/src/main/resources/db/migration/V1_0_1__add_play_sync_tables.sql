-- 增量迁移：补建跨端播放同步相关表
-- 如果 V1.0.0 迁移时 baseline-on-migrate 跳过了这些表，此处补建

-- 跨端播放状态同步表
CREATE TABLE IF NOT EXISTS vibemusic.user_play_state
(
    user_id      bigint                                not null,
    music_id     bigint                                null comment '当前播放歌曲 ID',
    music_name   varchar(255)                          null comment '歌曲名（冗余，减少跨端 resume 二次请求）',
    artist       varchar(255)                          null comment '歌手（冗余）',
    cover_url    varchar(512)                          null comment '封面 URL（冗余）',
    position_ms  bigint      default 0                 null comment '播放进度（毫秒）',
    duration_ms  bigint      default 0                 null comment '歌曲总时长（毫秒）',
    is_playing   tinyint     default 0                 null comment '是否播放中',
    play_mode    varchar(16) default 'order'           null comment '播放模式: order/loop/random',
    device_id    varchar(64)                           not null comment '设备标识',
    device_name  varchar(128)                          null comment '设备名称',
    version      bigint      default 0                 not null comment '乐观锁版本号（LWW 冲突解决）',
    updated_at   datetime    default CURRENT_TIMESTAMP not null on update CURRENT_TIMESTAMP,
    constraint pk_user_play_state
        primary key (user_id),
    constraint uk_user_device
        unique (user_id, device_id)
)
    comment '跨端播放状态同步' charset = utf8mb4;

-- 用户设备表
CREATE TABLE IF NOT EXISTS vibemusic.user_device
(
    id           bigint auto_increment
        primary key,
    user_id      bigint                                not null comment '用户 ID',
    device_id    varchar(64)                           not null comment '设备唯一标识',
    device_name  varchar(128)                          null comment '设备名称（hostname）',
    platform     varchar(16)                          null comment '平台: web / qt / mini',
    is_online    tinyint     default 0                 not null comment '是否在线: 1 在线 / 0 离线',
    last_seen_at datetime    default CURRENT_TIMESTAMP null on update CURRENT_TIMESTAMP comment '最后活跃时间',
    created_at   datetime    default CURRENT_TIMESTAMP not null,
    constraint uk_device
        unique (user_id, device_id)
)
    comment '用户设备表（跨端同步）' charset = utf8mb4;

SET @idx_exists = (SELECT COUNT(*) FROM information_schema.statistics WHERE table_schema = 'vibemusic' AND table_name = 'user_device' AND index_name = 'idx_user_online');
SET @sql = IF(@idx_exists = 0, 'CREATE INDEX idx_user_online ON vibemusic.user_device (user_id, is_online)', 'SELECT 1');
PREPARE stmt FROM @sql;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;
