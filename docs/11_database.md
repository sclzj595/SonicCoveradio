# SonicCoveradio 数据库设计规范

## 概述

本文档定义了 SonicCoveradio 的数据库设计，包括 MySQL 业务数据库、Redis 缓存和搜索、以及 MinIO 对象存储的设计规范。

---

## MySQL 数据库设计

### 数据库配置

| 配置项 | 值 | 说明 |
|--------|-----|------|
| 数据库名 | vibemusic | 主业务数据库 |
| 字符集 | utf8mb4 | 支持完整 Unicode |
| 排序规则 | utf8mb4_unicode_ci | 统一排序规则 |
| 引擎 | InnoDB | 事务支持 |

### 表结构

#### 1. user 用户表

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | BIGINT | PRIMARY KEY, AUTO_INCREMENT | 主键 |
| username | VARCHAR(64) | NOT NULL, UNIQUE | 用户名 |
| password | VARCHAR(128) | NOT NULL | 密码（BCrypt） |
| nickname | VARCHAR(64) | - | 昵称 |
| avatar | VARCHAR(512) | - | 头像 URL |
| email | VARCHAR(128) | - | 邮箱 |
| phone | VARCHAR(32) | - | 手机号 |
| status | TINYINT | NOT NULL, DEFAULT 1 | 状态：1 正常 / 0 禁用 |
| create_time | DATETIME | NOT NULL, DEFAULT CURRENT_TIMESTAMP | 创建时间 |
| update_time | DATETIME | NOT NULL, ON UPDATE CURRENT_TIMESTAMP | 更新时间 |

**索引**:
- `uk_username`: 用户名唯一索引
- `idx_email`: 邮箱索引
- `idx_phone`: 手机号索引

#### 2. music 歌曲表

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | BIGINT | PRIMARY KEY, AUTO_INCREMENT | 主键 |
| name | VARCHAR(255) | NOT NULL | 歌曲名 |
| artist | VARCHAR(255) | - | 歌手 |
| artist_id | BIGINT | - | 歌手 ID |
| album | VARCHAR(255) | - | 专辑 |
| cover | VARCHAR(512) | - | 封面 URL |
| duration | INT | NOT NULL, DEFAULT 0 | 时长（毫秒） |
| fee | TINYINT | NOT NULL, DEFAULT 0 | 0 免费 / 1 VIP / 4 数字专辑 |
| source | VARCHAR(16) | NOT NULL, DEFAULT 'netease' | 音源来源 |
| source_id | VARCHAR(64) | - | 源平台歌曲 ID |
| audio_url | VARCHAR(512) | - | 自有 MinIO 音源地址 |
| lyric | MEDIUMTEXT | - | LRC 歌词缓存 |
| create_time | DATETIME | NOT NULL, DEFAULT CURRENT_TIMESTAMP | 创建时间 |
| update_time | DATETIME | NOT NULL, ON UPDATE CURRENT_TIMESTAMP | 更新时间 |

**索引**:
- `uk_source_id`: (source, source_id) 唯一索引
- `idx_artist_id`: 歌手 ID 索引
- `ft_name_artist`: (name, artist) 全文索引

#### 3. playlist 歌单表

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | BIGINT | PRIMARY KEY, AUTO_INCREMENT | 主键 |
| name | VARCHAR(128) | NOT NULL | 歌单名 |
| cover | VARCHAR(512) | - | 封面 URL |
| description | VARCHAR(512) | - | 描述 |
| creator_id | BIGINT | NOT NULL | 创建者 user.id |
| is_official | TINYINT | NOT NULL, DEFAULT 0 | 0 用户自建 / 1 官方 |
| special_type | INT | NOT NULL, DEFAULT 0 | 网易云特殊类型 |
| source | VARCHAR(16) | NOT NULL, DEFAULT 'local' | local / netease |
| source_id | VARCHAR(64) | - | 源平台歌单 ID |
| track_count | INT | NOT NULL, DEFAULT 0 | 歌曲数量 |
| create_time | DATETIME | NOT NULL, DEFAULT CURRENT_TIMESTAMP | 创建时间 |
| update_time | DATETIME | NOT NULL, ON UPDATE CURRENT_TIMESTAMP | 更新时间 |

**索引**:
- `idx_creator_id`: 创建者 ID 索引
- `idx_source`: (source, source_id) 索引

#### 4. playlist_music 歌单歌曲关联表

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | BIGINT | PRIMARY KEY, AUTO_INCREMENT | 主键 |
| playlist_id | BIGINT | NOT NULL | 歌单 ID |
| music_id | BIGINT | NOT NULL | 歌曲 ID |
| sort | INT | NOT NULL, DEFAULT 0 | 序号 |
| add_time | DATETIME | NOT NULL, DEFAULT CURRENT_TIMESTAMP | 添加时间 |

**索引**:
- `uk_playlist_music`: (playlist_id, music_id) 唯一索引
- `idx_music_id`: 歌曲 ID 索引

#### 5. user_like 用户喜欢歌曲表

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | BIGINT | PRIMARY KEY, AUTO_INCREMENT | 主键 |
| user_id | BIGINT | NOT NULL | 用户 ID |
| music_id | BIGINT | NOT NULL | 歌曲 ID |
| create_time | DATETIME | NOT NULL, DEFAULT CURRENT_TIMESTAMP | 创建时间 |

**索引**:
- `uk_user_music`: (user_id, music_id) 唯一索引
- `idx_music_id`: 歌曲 ID 索引

#### 6. user_history 播放历史记录表

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | BIGINT | PRIMARY KEY, AUTO_INCREMENT | 主键 |
| user_id | BIGINT | NOT NULL | 用户 ID |
| music_id | BIGINT | NOT NULL | 歌曲 ID |
| play_time | DATETIME | NOT NULL, DEFAULT CURRENT_TIMESTAMP | 播放时间 |
| play_count | INT | NOT NULL, DEFAULT 1 | 当日播放次数 |

**索引**:
- `idx_user_time`: (user_id, play_time DESC) 索引
- `idx_music_id`: 歌曲 ID 索引

#### 7. user_netease_bind 网易云绑定表

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | BIGINT | PRIMARY KEY, AUTO_INCREMENT | 主键 |
| user_id | BIGINT | NOT NULL, UNIQUE | 用户 ID |
| netease_uid | VARCHAR(64) | NOT NULL | 网易云 UID |
| cookie | TEXT | NOT NULL | 加密后的 Cookie |
| cookie_expire_time | DATETIME | - | Cookie 过期时间 |
| create_time | DATETIME | NOT NULL, DEFAULT CURRENT_TIMESTAMP | 创建时间 |
| update_time | DATETIME | NOT NULL, ON UPDATE CURRENT_TIMESTAMP | 更新时间 |

#### 9. user_import_record 导入记录表

| 字段 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | BIGINT | PRIMARY KEY, AUTO_INCREMENT | 主键 |
| user_id | BIGINT | NOT NULL | 用户 ID |
| import_type | TINYINT | NOT NULL | 1 收藏 / 2 歌单 |
| source_id | VARCHAR(64) | NOT NULL | 源 ID |
| status | TINYINT | NOT NULL DEFAULT 0 | 0 待导入 / 1 导入中 / 2 完成 / 3 失败 |
| total_count | INT | NOT NULL DEFAULT 0 | 总数 |
| success_count | INT | NOT NULL DEFAULT 0 | 成功数 |
| fail_count | INT | NOT NULL DEFAULT 0 | 失败数 |
| create_time | DATETIME | NOT NULL, DEFAULT CURRENT_TIMESTAMP | 创建时间 |
| update_time | DATETIME | NOT NULL, ON UPDATE CURRENT_TIMESTAMP | 更新时间 |

---

## Redis 设计

### RedisSearch 索引

#### music 索引

```redis
FT.CREATE music_idx ON HASH PREFIX 1 "music:" SCHEMA \
    id NUMERIC SORTABLE \
    name TEXT WEIGHT 5.0 \
    artist TEXT WEIGHT 3.0 \
    album TEXT WEIGHT 1.0 \
    source TEXT \
    fee NUMERIC \
    duration NUMERIC SORTABLE
```

#### 搜索查询示例

```redis
FT.SEARCH music_idx "周杰伦 晴天" LIMIT 0 20
FT.SEARCH music_idx "@artist:{周杰伦}" LIMIT 0 20
FT.SEARCH music_idx "@fee:[0 0]" LIMIT 0 20 SORTBY duration DESC
```

### 缓存键设计

| 键名 | 类型 | 说明 | TTL |
|------|------|------|-----|
| `music:{id}` | HASH | 歌曲详情 | 30 分钟 |
| `playurl:{musicId}` | STRING | 播放链接 | 5 分钟 |
| `lyric:{musicId}` | STRING | 歌词 | 24 小时 |
| `user:{userId}` | HASH | 用户信息 | 15 分钟 |
| `playlist:{playlistId}` | HASH | 歌单详情 | 30 分钟 |
| `playlist_music:{playlistId}` | LIST | 歌单歌曲列表 | 15 分钟 |
| `like:{userId}` | SET | 用户喜欢歌曲 ID 集合 | - |
| `history:{userId}` | ZSET | 播放历史（score 为时间戳） | - |
| `search:{keyword}` | STRING | 搜索结果缓存 | 10 分钟 |

### Session 存储

| 键名 | 类型 | 说明 | TTL |
|------|------|------|-----|
| `session:{sessionId}` | HASH | 用户会话 | 2 小时 |
| `qrcode:{qrcodeId}` | STRING | 二维码状态 | 5 分钟 |

---

## MinIO 设计

### Bucket 结构

| Bucket | 用途 | 访问权限 |
|--------|------|----------|
| `audio` | 音频文件存储 | 公开只读 |
| `cover` | 封面图片存储 | 公开只读 |
| `avatar` | 用户头像存储 | 公开只读 |

### 文件命名规范

```
{类型}/{年份}/{月份}/{MD5哈希}.{扩展名}

示例：
audio/2026/07/a1b2c3d4e5f6.mp3
cover/2026/07/a1b2c3d4e5f6.jpg
avatar/2026/07/a1b2c3d4e5f6.png
```

### 对象元数据

| 元数据键 | 说明 | 示例 |
|----------|------|------|
| `X-Amz-Meta-Original-Name` | 原始文件名 | `晴天.mp3` |
| `X-Amz-Meta-Source` | 来源 | `netease` |
| `X-Amz-Meta-Source-Id` | 源平台 ID | `123456` |
| `X-Amz-Meta-Duration` | 时长（毫秒） | `245000` |

---

## 数据库设计审查清单

### MySQL
- ☑ 所有表使用 InnoDB 引擎
- ☑ 所有表包含 create_time 和 update_time 字段
- ☑ 外键关系通过业务层保证，不使用数据库外键约束
- ☑ 索引合理，避免冗余索引
- ☑ 字符串字段长度合理
- ☑ 使用 utf8mb4 字符集
- ☑ 软删除使用 is_deleted 字段
- ☑ 金额/时长使用 INT/BIGINT 存储

### Redis
- ☑ 使用 RedisSearch 进行全文搜索
- ☑ 缓存键命名规范统一
- ☑ 设置合理的 TTL
- ☑ 复杂对象使用 HASH 类型
- ☑ 集合类型使用 SET/ZSET

### MinIO
- ☑ Bucket 按功能分类
- ☑ 文件命名使用哈希值防冲突
- ☑ 设置合理的访问权限
- ☑ 添加必要的元数据