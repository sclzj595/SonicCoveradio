-- ============================================================
-- 修复脚本：统一表结构，解决 V1.0.0/V1.0.1 冲突问题
-- ============================================================

-- 1. 如果旧的 sync_state 表存在，重命名并迁移数据到 user_play_state
SET @sync_state_exists = (SELECT COUNT(*) FROM information_schema.tables WHERE table_schema = 'vibemusic' AND table_name = 'sync_state');
SET @user_play_state_exists = (SELECT COUNT(*) FROM information_schema.tables WHERE table_schema = 'vibemusic' AND table_name = 'user_play_state');

-- 如果 sync_state 存在但 user_play_state 不存在，创建 user_play_state 并迁移数据
SET @sql_create_ups = IF(
    @sync_state_exists = 1 AND @user_play_state_exists = 0,
    'CREATE TABLE vibemusic.user_play_state (
        user_id      bigint                                not null,
        music_id     bigint                                null comment ''当前播放歌曲 ID'',
        music_name   varchar(255)                          null comment ''歌曲名（冗余）'',
        artist       varchar(255)                          null comment ''歌手（冗余）'',
        cover_url    varchar(512)                          null comment ''封面 URL（冗余）'',
        position_ms  bigint      default 0                 null comment ''播放进度（毫秒）'',
        duration_ms  bigint      default 0                 null comment ''歌曲总时长（毫秒）'',
        is_playing   tinyint     default 0                 null comment ''是否播放中'',
        play_mode    varchar(16) default ''order''           null comment ''播放模式: order/loop/random'',
        device_id    varchar(64)                           not null comment ''设备标识'',
        device_name  varchar(128)                          null comment ''设备名称'',
        version      bigint      default 0                 not null comment ''乐观锁版本号'',
        updated_at   datetime    default CURRENT_TIMESTAMP not null on update CURRENT_TIMESTAMP,
        constraint pk_user_play_state primary key (user_id),
        constraint uk_user_device unique (user_id, device_id)
    ) comment ''跨端播放状态同步'' charset = utf8mb4',
    'SELECT 1'
);
PREPARE stmt FROM @sql_create_ups;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 迁移 sync_state 数据到 user_play_state
SET @sql_migrate_ups = IF(
    @sync_state_exists = 1 AND @user_play_state_exists = 0,
    'INSERT IGNORE INTO vibemusic.user_play_state (user_id, music_id, position_ms, play_mode, is_playing, device_id, version, updated_at)
     SELECT user_id, song_id, ROUND(progress_sec * 1000), play_mode, is_playing, device_id, 0, updated_at FROM vibemusic.sync_state',
    'SELECT 1'
);
PREPARE stmt FROM @sql_migrate_ups;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 重命名旧表为 sync_state_backup
SET @sql_rename_old = IF(
    @sync_state_exists = 1,
    'ALTER TABLE vibemusic.sync_state RENAME TO vibemusic.sync_state_backup',
    'SELECT 1'
);
PREPARE stmt FROM @sql_rename_old;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 2. 确保 user_device 表存在（如果不存在则创建）
SET @user_device_exists = (SELECT COUNT(*) FROM information_schema.tables WHERE table_schema = 'vibemusic' AND table_name = 'user_device');
SET @sql_create_ud = IF(
    @user_device_exists = 0,
    'CREATE TABLE vibemusic.user_device (
        id           bigint auto_increment primary key,
        user_id      bigint                                not null comment ''用户 ID'',
        device_id    varchar(64)                           not null comment ''设备唯一标识'',
        device_name  varchar(128)                          null comment ''设备名称（hostname）'',
        platform     varchar(16)                           null comment ''平台: web / qt / mini'',
        is_online    tinyint     default 0                 not null comment ''是否在线: 1 在线 / 0 离线'',
        last_seen_at datetime    default CURRENT_TIMESTAMP null on update CURRENT_TIMESTAMP comment ''最后活跃时间'',
        created_at   datetime    default CURRENT_TIMESTAMP not null,
        constraint uk_device unique (user_id, device_id)
    ) comment ''用户设备表（跨端同步）'' charset = utf8mb4',
    'SELECT 1'
);
PREPARE stmt FROM @sql_create_ud;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 3. 确保 idx_user_online 索引存在（避免重复创建）
SET @idx_exists = (SELECT COUNT(*) FROM information_schema.statistics WHERE table_schema = 'vibemusic' AND table_name = 'user_device' AND index_name = 'idx_user_online');
SET @sql_idx = IF(@idx_exists = 0, 'CREATE INDEX idx_user_online ON vibemusic.user_device (user_id, is_online)', 'SELECT 1');
PREPARE stmt FROM @sql_idx;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;

-- 4. 确保 user_play_state 的索引存在
SET @idx_ups_exists = (SELECT COUNT(*) FROM information_schema.statistics WHERE table_schema = 'vibemusic' AND table_name = 'user_play_state' AND index_name = 'uk_user_device');
SET @sql_idx_ups = IF(@idx_ups_exists = 0 AND @user_play_state_exists = 1, 'ALTER TABLE vibemusic.user_play_state ADD CONSTRAINT uk_user_device UNIQUE (user_id, device_id)', 'SELECT 1');
PREPARE stmt FROM @sql_idx_ups;
EXECUTE stmt;
DEALLOCATE PREPARE stmt;
