create table comment
(
    id          bigint auto_increment
        primary key,
    target_type tinyint                            not null comment '1 歌曲 / 2 歌单',
    target_id   bigint                             not null,
    user_id     bigint                             not null,
    parent_id   bigint                             null comment '父评论 ID',
    content     varchar(1024)                      not null,
    like_count  int      default 0                 not null,
    is_deleted  tinyint  default 0                 not null,
    create_time datetime default CURRENT_TIMESTAMP not null,
    update_time datetime default CURRENT_TIMESTAMP not null on update CURRENT_TIMESTAMP
)
    comment '评论表';

create index idx_parent_id
    on comment (parent_id);

create index idx_target
    on comment (target_type asc, target_id asc, create_time desc);

create index idx_user_id
    on comment (user_id);

create table flyway_schema_history
(
    installed_rank int                                 not null
        primary key,
    version        varchar(50)                         null,
    description    varchar(200)                        not null,
    type           varchar(20)                         not null,
    script         varchar(1000)                       not null,
    checksum       int                                 null,
    installed_by   varchar(100)                        not null,
    installed_on   timestamp default CURRENT_TIMESTAMP not null,
    execution_time int                                 not null,
    success        tinyint(1)                          not null
);

create index flyway_schema_history_s_idx
    on flyway_schema_history (success);

create table music
(
    id          bigint auto_increment
        primary key,
    name        varchar(255)                          not null comment '歌曲名',
    artist      varchar(255)                          null comment '歌手',
    artist_id   bigint                                null comment '歌手 ID',
    album       varchar(255)                          null comment '专辑',
    cover       varchar(512)                          null comment '封面 URL',
    duration    int         default 0                 not null comment '时长（毫秒）',
    fee         tinyint     default 0                 not null comment '0 免费 / 1 VIP / 4 数字专辑',
    source      varchar(16) default 'netease'         not null comment 'netease / minio / qq',
    source_id   varchar(64)                           null comment '源平台歌曲 ID',
    audio_url   varchar(512)                          null comment '自有 MinIO 音源地址',
    lyric       mediumtext                            null comment 'LRC 歌词缓存',
    create_time datetime    default CURRENT_TIMESTAMP not null,
    update_time datetime    default CURRENT_TIMESTAMP not null on update CURRENT_TIMESTAMP,
    constraint uk_source_id
        unique (source, source_id)
)
    comment '歌曲表（RedisSearch 索引数据源）';

create fulltext index ft_name_artist
    on music (name, artist);

create index idx_artist_id
    on music (artist_id);

create table playlist
(
    id           bigint auto_increment
        primary key,
    name         varchar(128)                          not null comment '歌单名',
    cover        varchar(512)                          null,
    description  varchar(512)                          null,
    creator_id   bigint                                not null comment '创建者 user.id',
    is_official  tinyint     default 0                 not null comment '0 用户自建 / 1 官方',
    special_type int         default 0                 not null comment '网易云特殊类型（如红心歌单）',
    source       varchar(16) default 'local'           not null comment 'local / netease',
    source_id    varchar(64)                           null,
    track_count  int         default 0                 not null,
    create_time  datetime    default CURRENT_TIMESTAMP not null,
    update_time  datetime    default CURRENT_TIMESTAMP not null on update CURRENT_TIMESTAMP
)
    comment '歌单表';

create index idx_creator_id
    on playlist (creator_id);

create index idx_source
    on playlist (source, source_id);

create table playlist_music
(
    id          bigint auto_increment
        primary key,
    playlist_id bigint                             not null,
    music_id    bigint                             not null,
    sort        int      default 0                 not null comment '序号',
    add_time    datetime default CURRENT_TIMESTAMP not null,
    constraint uk_playlist_music
        unique (playlist_id, music_id)
)
    comment '歌单歌曲关联表';

create index idx_music_id
    on playlist_music (music_id);

create table search_history
(
    id          bigint auto_increment
        primary key,
    user_id     bigint                                not null comment '平台用户 ID',
    keyword     varchar(128)                          not null comment '搜索关键词',
    source      varchar(16) default 'web'             null comment '来源端：web / qt / mini',
    create_time datetime    default CURRENT_TIMESTAMP not null
)
    comment '搜索历史记录表';

create index idx_user_time
    on search_history (user_id asc, create_time desc);

create table sync_history
(
    id           bigint auto_increment
        primary key,
    user_id      bigint                                not null,
    song_id      bigint                                not null,
    played_at    datetime    default CURRENT_TIMESTAMP null,
    progress_sec double      default 0                 null comment '播放进度（秒）',
    source       varchar(32) default 'desktop'         null comment '来源端: desktop/web/miniprogram',
    device_id    varchar(64) default ''                null comment '设备标识'
)
    comment '播放历史同步' charset = utf8mb4;

create index idx_user_time
    on sync_history (user_id, played_at);

create table sync_recommend_cache
(
    id         bigint auto_increment
        primary key,
    user_id    bigint                             not null,
    cache_key  varchar(64)                        not null comment '缓存键: daily/home/ranking',
    cache_json text                               null comment '缓存数据 JSON',
    expires_at datetime                           null comment '过期时间',
    created_at datetime default CURRENT_TIMESTAMP null
)
    comment '推荐数据跨端缓存' charset = utf8mb4;

create index idx_user_key
    on sync_recommend_cache (user_id, cache_key);

create table sync_state
(
    id           bigint auto_increment
        primary key,
    user_id      bigint                                not null,
    device_id    varchar(64)                           not null comment '设备标识',
    song_id      bigint                                null comment '当前播放歌曲',
    progress_sec double      default 0                 null comment '播放进度（秒）',
    queue_json   text                                  null comment '播放队列 JSON',
    queue_index  int         default 0                 null comment '队列位置',
    play_mode    varchar(16) default 'sequential'      null comment '播放模式',
    is_playing   tinyint     default 0                 null comment '是否播放中',
    updated_at   datetime    default CURRENT_TIMESTAMP null on update CURRENT_TIMESTAMP,
    constraint uk_user_device
        unique (user_id, device_id)
)
    comment '跨端播放状态同步' charset = utf8mb4;

create table user
(
    id          bigint auto_increment comment '主键'
        primary key,
    username    varchar(64)                        not null comment '用户名',
    password    varchar(128)                       not null comment '密码（BCrypt）',
    nickname    varchar(64)                        null comment '昵称',
    avatar      varchar(512)                       null comment '头像 URL',
    email       varchar(128)                       null comment '邮箱',
    phone       varchar(32)                        null comment '手机号',
    status      tinyint  default 1                 not null comment '状态：1 正常 / 0 禁用',
    create_time datetime default CURRENT_TIMESTAMP not null,
    update_time datetime default CURRENT_TIMESTAMP not null on update CURRENT_TIMESTAMP,
    constraint uk_username
        unique (username)
)
    comment '用户表';

create index idx_email
    on user (email);

create index idx_phone
    on user (phone);

create table user_history
(
    id         bigint auto_increment
        primary key,
    user_id    bigint                             not null,
    music_id   bigint                             not null,
    play_time  datetime default CURRENT_TIMESTAMP not null,
    play_count int      default 1                 not null comment '当日播放次数'
)
    comment '播放历史记录表';

create index idx_music_id
    on user_history (music_id);

create index idx_user_time
    on user_history (user_id asc, play_time desc);

create table user_import_record
(
    id                    bigint auto_increment
        primary key,
    user_id               bigint                                not null,
    source                varchar(16)                           not null comment 'link 手动链接 / netease 网易云同步',
    source_ref            varchar(128)                          null comment '链接 URL 或 网易云歌单 ID',
    target_playlist_id    bigint                                null comment '导入到本平台的 playlist.id',
    total                 int         default 0                 not null comment '总歌曲数',
    success_count         int         default 0                 not null,
    failed_count          int         default 0                 not null,
    failed_playlist_count int         default 0                 not null comment '歌单同步失败数',
    failed_track_count    int         default 0                 not null comment '曲目同步失败数',
    status                varchar(16) default 'pending'         not null comment 'pending / running / success / failed',
    error_msg             varchar(512)                          null,
    start_time            datetime                              null,
    finish_time           datetime                              null,
    create_time           datetime    default CURRENT_TIMESTAMP not null
)
    comment '用户导入记录表（链接 / 网易云同步）';

create index idx_status
    on user_import_record (status);

create index idx_user_source
    on user_import_record (user_id, source);

create table user_like
(
    id          bigint auto_increment
        primary key,
    user_id     bigint                             not null,
    music_id    bigint                             not null,
    create_time datetime default CURRENT_TIMESTAMP not null,
    constraint uk_user_music
        unique (user_id, music_id)
)
    comment '用户喜欢歌曲表';

create index idx_music_id
    on user_like (music_id);

create table user_netease_bind
(
    id               bigint auto_increment
        primary key,
    user_id          bigint                                not null comment '平台用户 user.id',
    netease_uid      bigint                                not null comment '网易云用户 UID',
    netease_nickname varchar(128)                          null comment '网易云昵称（冗余展示用）',
    netease_avatar   varchar(512)                          null comment '网易云头像',
    vip_level        varchar(16) default 'none'            null comment 'none / vip / svip',
    cookie_cache_key varchar(128)                          not null comment 'Redis 中 Cookie 的 key，形如 netease:cookie:{userId}',
    bind_time        datetime    default CURRENT_TIMESTAMP not null comment '绑定时间',
    last_sync_time   datetime                              null comment '最后同步歌单时间',
    last_sync_status varchar(16)                           null comment 'success / failed / running',
    unbind_time      datetime                              null comment '解绑时间',
    status           tinyint     default 1                 not null comment '1 已绑定 / 0 已解绑',
    create_time      datetime    default CURRENT_TIMESTAMP not null,
    update_time      datetime    default CURRENT_TIMESTAMP not null on update CURRENT_TIMESTAMP,
    constraint uk_netease_uid
        unique (netease_uid),
    constraint uk_user_id
        unique (user_id)
)
    comment '用户网易云绑定表';

create index idx_status
    on user_netease_bind (status);

create table user_sync_config
(
    id               bigint auto_increment
        primary key,
    user_id          bigint                             not null,
    sync_enabled     tinyint  default 1                 null comment '全局同步开关',
    sync_playlist    tinyint  default 1                 null comment '歌单同步',
    sync_likes       tinyint  default 1                 null comment '红心/收藏同步',
    sync_history     tinyint  default 1                 null comment '播放历史同步',
    sync_progress    tinyint  default 1                 null comment '播放进度同步',
    sync_preferences tinyint  default 1                 null comment '偏好设置同步',
    update_time      datetime default CURRENT_TIMESTAMP null on update CURRENT_TIMESTAMP,
    constraint user_id
        unique (user_id)
)
    comment '用户同步配置' charset = utf8mb4;

