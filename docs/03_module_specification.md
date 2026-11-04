# SonicCoveradio 模块规范

## 概述

本文档指定了 SonicCoveradio 中每个模块的职责、接口和约束。

---

## 后端模块

### Controller 层

#### AuthController

**职责**：用户认证相关接口（登录、注册、验证码）

**接口**：

| 方法 | 路径 | 描述 |
|------|------|------|
| POST | `/web/auth/login` | 用户登录 |
| POST | `/web/auth/register` | 用户注册 |
| GET | `/web/auth/captcha` | 获取验证码 |

#### MusicController

**职责**：音乐播放相关接口

**接口**：

| 方法 | 路径 | 描述 |
|------|------|------|
| GET | `/web/music/{id}` | 获取音乐详情 |
| GET | `/web/music/{id}/play-url` | 获取播放链接 |
| GET | `/web/music/{id}/lyric` | 获取歌词 |

#### PlaylistController

**职责**：歌单管理相关接口

**接口**：

| 方法 | 路径 | 描述 |
|------|------|------|
| GET | `/web/playlist` | 获取用户歌单列表 |
| GET | `/web/playlist/{id}` | 获取歌单详情 |
| POST | `/web/playlist` | 创建歌单 |
| DELETE | `/web/playlist/{id}` | 删除歌单 |
| POST | `/web/playlist/{id}/music` | 添加歌曲到歌单 |
| DELETE | `/web/playlist/{id}/music/{musicId}` | 从歌单移除歌曲 |

#### SearchController

**职责**：搜索相关接口

**接口**：

| 方法 | 路径 | 描述 |
|------|------|------|
| GET | `/web/search` | 搜索音乐 |
| GET | `/web/search/history` | 获取搜索历史 |
| DELETE | `/web/search/history` | 清空搜索历史 |

#### LikeController

**职责**：收藏相关接口

**接口**：

| 方法 | 路径 | 描述 |
|------|------|------|
| POST | `/web/like/{musicId}` | 收藏歌曲 |
| DELETE | `/web/like/{musicId}` | 取消收藏 |
| GET | `/web/like` | 获取收藏列表 |

#### HistoryController

**职责**：播放历史相关接口

**接口**：

| 方法 | 路径 | 描述 |
|------|------|------|
| GET | `/web/history` | 获取播放历史 |
| DELETE | `/web/history/{musicId}` | 删除播放记录 |
| DELETE | `/web/history` | 清空播放历史 |

#### NeteaseController

**职责**：网易云代理相关接口

**接口**：

| 方法 | 路径 | 描述 |
|------|------|------|
| GET | `/common/netease/qr` | 获取网易云扫码登录二维码 |
| GET | `/common/netease/qr/check` | 检查扫码状态 |
| POST | `/common/netease/bind` | 绑定网易云账号 |

#### PlaySyncController

**职责**：跨端播放同步相关接口

**接口**：

| 方法 | 路径 | 描述 |
|------|------|------|
| POST | `/common/play-sync/update` | 更新播放状态 |
| GET | `/common/play-sync/poll` | 轮询播放状态 |

---

### Service 层

#### AuthService

**职责**：认证业务逻辑

**接口**：

| 方法 | 描述 |
|------|------|
| `login(LoginDTO)` | 用户登录 |
| `register(RegisterDTO)` | 用户注册 |
| `verifyToken(String)` | 验证 Token |

#### MusicService

**职责**：音乐业务逻辑

**接口**：

| 方法 | 描述 |
|------|------|
| `getMusicById(String)` | 获取音乐详情 |
| `getPlayUrl(String)` | 获取播放链接 |
| `getLyric(String)` | 获取歌词 |

#### PlaylistService

**职责**：歌单业务逻辑

**接口**：

| 方法 | 描述 |
|------|------|
| `getUserPlaylists(Long)` | 获取用户歌单列表 |
| `getPlaylistById(Long)` | 获取歌单详情 |
| `createPlaylist(CreatePlaylistDTO)` | 创建歌单 |
| `deletePlaylist(Long)` | 删除歌单 |
| `addMusicToPlaylist(Long, String)` | 添加歌曲到歌单 |
| `removeMusicFromPlaylist(Long, String)` | 从歌单移除歌曲 |

#### SearchService

**职责**：搜索业务逻辑

**接口**：

| 方法 | 描述 |
|------|------|
| `search(String, int, int)` | 搜索音乐 |
| `getSearchHistory(Long)` | 获取搜索历史 |
| `clearSearchHistory(Long)` | 清空搜索历史 |

#### LikeService

**职责**：收藏业务逻辑

**接口**：

| 方法 | 描述 |
|------|------|
| `like(Long, String)` | 收藏歌曲 |
| `unlike(Long, String)` | 取消收藏 |
| `getLikes(Long)` | 获取收藏列表 |

#### HistoryService

**职责**：播放历史业务逻辑

**接口**：

| 方法 | 描述 |
|------|------|
| `getHistory(Long)` | 获取播放历史 |
| `deleteHistory(Long, String)` | 删除播放记录 |
| `clearHistory(Long)` | 清空播放历史 |

#### NeteaseService

**职责**：网易云代理业务逻辑

**接口**：

| 方法 | 描述 |
|------|------|
| `getQrCode()` | 获取扫码登录二维码 |
| `checkQrStatus(String)` | 检查扫码状态 |
| `bindAccount(Long, String)` | 绑定网易云账号 |

#### PlaySyncService

**职责**：跨端播放同步业务逻辑（Redis Hash 存储，TTL 24h）

**接口**：

| 方法 | 描述 |
|------|------|
| `push(Long, Long, Double, Boolean, String, String, String)` | 上报播放状态到 Redis |
| `poll(Long)` | 轮询拉取远端播放状态 |

#### SyncConfigService

**职责**：用户同步项开关配置（读/写 MySQL user_sync_config 表）

**接口**：

| 方法 | 描述 |
|------|------|
| `getConfig(Long)` | 获取用户同步配置 |
| `updateConfig(Long, Map)` | 更新同步项开关 |

---

### Facade 层

#### MinIoFacade

**职责**：MinIO 对象存储封装

**接口**：

| 方法 | 描述 |
|------|------|
| `upload(String, InputStream)` | 上传文件 |
| `download(String)` | 下载文件 |
| `delete(String)` | 删除文件 |
| `getUrl(String)` | 获取文件访问 URL |

#### RedisSearchFacade

**职责**：RedisSearch 全文搜索封装

**接口**：

| 方法 | 描述 |
|------|------|
| `createIndex(String, Map<String, String>)` | 创建索引 |
| `search(String, String, int, int)` | 执行搜索 |
| `addDocument(String, String, Map<String, Object>)` | 添加文档 |
| `deleteDocument(String, String)` | 删除文档 |

#### NeteaseApiFacade

**职责**：网易云代理 API 封装

**接口**：

| 方法 | 描述 |
|------|------|
| `search(String, int, int)` | 搜索音乐 |
| `getMusicDetail(String)` | 获取音乐详情 |
| `getPlayUrl(String)` | 获取播放链接 |
| `getLyric(String)` | 获取歌词 |
| `getQrCode()` | 获取扫码登录二维码 |
| `checkQrStatus(String)` | 检查扫码状态 |

---

### Strategy 层

#### MusicSourceStrategy

**职责**：音乐来源策略接口

**接口**：

| 方法 | 描述 |
|------|------|
| `getPlayUrl(String)` | 获取播放链接 |

**实现类**：

| 类 | 描述 |
|----|------|
| `LocalMinIoStrategy` | 本地 MinIO 策略 |
| `NeteaseProxyStrategy` | 网易云代理策略 |

#### MusicSourceFactory

**职责**：音乐来源策略工厂

**接口**：

| 方法 | 描述 |
|------|------|
| `create(String)` | 根据来源创建策略 |

---

### Mapper 层

#### MusicMapper

**职责**：音乐数据访问

**接口**：

| 方法 | 描述 |
|------|------|
| `selectById(String)` | 根据 ID 查询 |
| `selectList(QueryWrapper)` | 条件查询 |
| `insert(MusicEntity)` | 插入数据 |
| `updateById(MusicEntity)` | 更新数据 |
| `deleteById(String)` | 删除数据 |

#### UserMapper

**职责**：用户数据访问

**接口**：

| 方法 | 描述 |
|------|------|
| `selectById(Long)` | 根据 ID 查询 |
| `selectByUsername(String)` | 根据用户名查询 |
| `insert(UserEntity)` | 插入数据 |
| `updateById(UserEntity)` | 更新数据 |

#### PlaylistMapper

**职责**：歌单数据访问

**接口**：

| 方法 | 描述 |
|------|------|
| `selectByUserId(Long)` | 根据用户 ID 查询 |
| `selectById(Long)` | 根据 ID 查询 |
| `insert(PlaylistEntity)` | 插入数据 |
| `deleteById(Long)` | 删除数据 |

#### UserLikeMapper

**职责**：收藏数据访问

**接口**：

| 方法 | 描述 |
|------|------|
| `selectByUserId(Long)` | 根据用户 ID 查询 |
| `selectByUserIdAndMusicId(Long, String)` | 根据用户 ID 和音乐 ID 查询 |
| `insert(UserLikeEntity)` | 插入数据 |
| `deleteByUserIdAndMusicId(Long, String)` | 删除数据 |

#### UserHistoryMapper

**职责**：播放历史数据访问

**接口**：

| 方法 | 描述 |
|------|------|
| `selectByUserId(Long)` | 根据用户 ID 查询 |
| `insert(UserHistoryEntity)` | 插入数据 |
| `deleteByUserIdAndMusicId(Long, String)` | 删除数据 |
| `deleteByUserId(Long)` | 清空用户历史 |

---

## 前端模块

### Vue Web

#### views/

| 组件 | 描述 |
|------|------|
| `Home` | 首页，推荐音乐 |
| `Search` | 搜索页面 |
| `Likes` | 收藏列表 |
| `History` | 播放历史 |
| `PlaylistDetail` | 歌单详情 |
| `Playlists` | 歌单列表 |
| `Login` | 登录页面 |

#### components/

| 组件 | 描述 |
|------|------|
| `AppHeader` | 页面头部导航 |
| `PlayerBar` | 底部播放控制栏 |
| `SongRow` | 歌曲列表行 |
| `FullScreenLyric` | 全屏歌词展示 |
| `CommentModal` | 评论弹窗 |
| `Toast` | 轻量级通知 |

#### store/

| 模块 | 描述 |
|------|------|
| `auth` | 认证状态管理 |
| `player` | 播放状态管理 |
| `theme` | 主题状态管理 |

#### api/

| 模块 | 描述 |
|------|------|
| `auth` | 认证 API |
| `music` | 音乐 API |
| `playlist` | 歌单 API |
| `search` | 搜索 API |
| `like` | 收藏 API |
| `history` | 历史 API |
| `netease` | 网易云 API |
| `recommend` | 推荐 API |

---

### Qt Desktop

#### ui/

| 组件 | 描述 |
|------|------|
| `MainWindow` | 主窗口 |
| `HomeWidget` | 首页 |
| `SearchWidget` | 搜索页面 |
| `PlayerBar` | 播放控制栏 |
| `ImmersivePlayerWidget` | 沉浸式播放器 |
| `FullScreenLyricWidget` | 全屏歌词 |
| `PlaylistWidget` | 播放列表 |
| `PlaylistDetailWidget` | 歌单详情 |
| `LikesWidget` | 收藏列表 |
| `HistoryWidget` | 播放历史 |
| `SettingsWidget` | 设置页面 |
| `LoginWidget` | 登录页面 |

#### domain/

| 组件 | 描述 |
|------|------|
| `PlaybackStateMachine` | 播放状态机 |
| `PlaybackSession` | 播放会话 |
| `PlaybackSessionManager` | 播放会话管理器 |
| `PlaybackEventBus` | 播放事件总线 |
| `PlaybackModels` | 播放模型 |

#### core/

| 组件 | 描述 |
|------|------|
| `AudioEngine` | 音频引擎 |
| `HttpClient` | HTTP 客户端 |
| `NetworkService` | 网络服务 |
| `LyricParser` | 歌词解析器 |
| `ImageLoader` | 图片加载器 |
| `ThemeManager` | 主题管理器 |
| `NetworkWorker` | 网络工作线程 |
| `WorkerThread` | 工作线程 |

#### service/

| 组件 | 描述 |
|------|------|
| `SearchService` | 搜索服务 |

#### repository/

| 组件 | 描述 |
|------|------|
| `PlaybackRepository` | 播放数据仓库 |

---

## 模块依赖总结

### 后端依赖

```
Controller 层
    ├── AuthController → AuthService
    ├── MusicController → MusicService
    ├── PlaylistController → PlaylistService
    ├── SearchController → SearchService
    ├── LikeController → LikeService
    ├── HistoryController → HistoryService
    ├── NeteaseController → NeteaseService
    └── PlaySyncController → PlaySyncService

Service 层
    ├── AuthService → UserMapper
    ├── MusicService → MusicMapper, MinIoFacade, NeteaseApiFacade, RedisSearchFacade
    ├── PlaylistService → PlaylistMapper, PlaylistMusicMapper
    ├── SearchService → SearchHistoryMapper, RedisSearchFacade, NeteaseApiFacade
    ├── LikeService → UserLikeMapper
    ├── HistoryService → UserHistoryMapper
    ├── NeteaseService → NeteaseApiFacade, UserNeteaseBindMapper
    └── PlaySyncService → Redis

Facade 层
    ├── MinIoFacade → MinIO SDK
    ├── RedisSearchFacade → Redis SDK
    └── NeteaseApiFacade → OkHttp

Strategy 层
    ├── MusicSourceFactory → LocalMinIoStrategy, NeteaseProxyStrategy
    ├── LocalMinIoStrategy → MinIoFacade
    └── NeteaseProxyStrategy → NeteaseApiFacade
```

### Qt 客户端依赖

```
ui/
    ├── MainWindow → 所有 UI 组件
    ├── PlayerBar → AudioEngine, ThemeManager
    ├── ImmersivePlayerWidget → SCVinylWidget, LyricOverlay
    ├── SearchWidget → SearchService
    └── SettingsWidget → ThemeManager

domain/
    ├── PlaybackStateMachine → PlaybackSession
    ├── PlaybackSessionManager → PlaybackSession, PlaybackEventBus
    └── PlaybackEventBus → 所有订阅者

core/
    ├── AudioEngine → NetworkService
    ├── NetworkService → HttpClient
    ├── ThemeManager → QSS 样式表
    └── NetworkWorker → WorkerThread

service/
    └── SearchService → NetworkService
```

---

## 模块审查清单

对于新模块，验证：

- ☑ 有清晰的职责定义
- ☑ 有接口定义
- ☑ 遵循分层依赖规则
- ☑ 无循环依赖
- ☑ 使用 DTO/VO/Entity 隔离
- ☑ 使用 Facade 封装第三方依赖
- ☑ 有统一的错误处理
- ☑ 遵循命名规范
- ☑ 有适当的日志记录
- ☑ 有测试覆盖