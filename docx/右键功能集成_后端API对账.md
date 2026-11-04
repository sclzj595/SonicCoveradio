# 右键功能集成 - 后端 API 对账与实施前置文档

| 项 | 内容 |
|----|------|
| 文档版本 | v1.0 |
| 文档状态 | 对账完成 - 待用户确认决策点 |
| 创建日期 | 2026-07-16 |
| 上游 PRD | [右键功能集成PRD.md](file:///g:/GitLocal/lzjGlobalVideo/docx/右键功能集成PRD.md) |
| 关联规范 | [docs/03_module_specification.md](file:///g:/GitLocal/lzjGlobalVideo/docs/03_module_specification.md) · [docs/06_api_design.md](file:///g:/GitLocal/lzjGlobalVideo/docs/06_api_design.md) |
| 产品定位 | 沉浸式音乐播放器(去除社区功能,聚焦音乐核心) |

---

## 一、文档目的

本文档是 PRD `右键功能集成PRD.md` 落地前的**前置对账文档**,目标是:

1. 核对后端 SpringBoot 实际暴露的 API 与 PRD 中假设的 API 契约的差异
2. 核对 Qt 客户端 `PlayerController` / `PlaylistService` / `ApplicationContext` / `PlaylistQueue` 的实际接口签名
3. 明确"已存在"、"需扩展"、"需新增"三类工作项
4. 标记关键决策点,等待用户确认后方可进入实施阶段

**本阶段不写任何代码**,仅为后续 Phase 1 ~ Phase 8 的实施提供准确的事实基线。

---

## 二、后端 API 对账

### 2.1 收藏接口(LikeController)

后端文件:[backend-springboot/src/main/java/com/soniccoveradio/controller/web/LikeController.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/controller/web/LikeController.java)

#### 实际暴露的接口

| 方法 | 路径 | 路径参数 | 请求体 | 响应数据 |
|------|------|----------|--------|----------|
| GET | `/like/my` | - | - | `SearchPageVO`(含 list 字段) |
| GET | `/like` | - | - | `SearchPageVO`(分页形式) |
| GET | `/like/check/{musicId}` | `musicId: Long` | - | `Map<String, Boolean>` = `{liked: bool}` |
| POST | `/like/{musicId}` | `musicId: Long` | - | `Void` |
| DELETE | `/like/{musicId}` | `musicId: Long` | - | `Void` |

> 注:`context-path: /api` 由 application.yml 配置,实际请求路径为 `/api/like/...`(下同)。

#### 与 PRD 的差异

| PRD 假设 | 实际后端 | 差异类型 | 处理方案 |
|---------|---------|----------|----------|
| `GET /api/likes` | `GET /api/like` / `/api/like/my` | 路径单数 vs 复数 | Qt 端 LikeService 使用 `/like/my?limit=50` |
| `GET /api/likes/check?songId={id}` | `GET /api/like/check/{musicId}` | **路径参数 vs query 参数** | Qt 端 LikeService 改用 path 参数 |
| `POST /api/likes/toggle {songId, liked}` | `POST /api/like/{musicId}` + `DELETE /api/like/{musicId}` | **无 toggle 接口** | Qt 端 LikeService 根据本地缓存状态决定调用 POST 或 DELETE |

#### 结论

**后端无需改动**。Qt 端 `LikeService` 按实际接口封装即可。

---

### 2.2 歌单接口(PlaylistController)

后端文件:[backend-springboot/src/main/java/com/soniccoveradio/controller/web/PlaylistController.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/controller/web/PlaylistController.java)

#### 实际暴露的接口

| 方法 | 路径 | 路径参数 | 请求体 / Query | 响应数据 |
|------|------|----------|----------------|----------|
| GET | `/playlist` | - | - | `List<PlaylistVO>` |
| GET | `/playlist/my` | - | - | `List<PlaylistVO>`(Qt 兼容别名) |
| GET | `/playlist/{id}` | `id: Long` | - | `PlaylistDetailVO`(含 tracks) |
| POST | `/playlist` | - | `CreatePlaylistDTO {name, cover?, description?}` | `PlaylistVO` |
| PUT | `/playlist/{id}` | `id: Long` | Query: `name, cover, description` | `PlaylistVO` |
| DELETE | `/playlist/{id}` | `id: Long` | - | `Void` |
| POST | `/playlist/{id}/tracks/{musicId}` | `id, musicId: Long` | - | `Void` |
| DELETE | `/playlist/{id}/tracks/{musicId}` | `id, musicId: Long` | - | `Void` |
| POST | `/playlist/{id}/tracks/reorder` | `id: Long` | `{trackIds: List<Long>}` | `Void` |

#### 与 PRD 的差异

| PRD 假设 | 实际后端 | 差异类型 | 处理方案 |
|---------|---------|----------|----------|
| `GET /api/playlists` | `GET /api/playlist` / `/api/playlist/my` | 路径单数 vs 复数 | Qt 端使用 `/playlist/my` |
| `POST /api/playlists/{id}/tracks {songId}` | `POST /api/playlist/{id}/tracks/{musicId}` | **musicId 在 path,非 body** | Qt 端构造 URL 时拼接 musicId |
| `DELETE /api/playlists/{id}/tracks/{songId}` | `DELETE /api/playlist/{id}/tracks/{musicId}` | 一致(仅单复数差异) | 同上 |
| `POST /api/playlists {name, songId}` | `POST /api/playlist {name, cover?, description?}` | **不支持 songId 同时添加歌曲** | Qt 端分两步:① POST /playlist 创建;② POST /playlist/{id}/tracks/{musicId} 添加 |

#### 结论

**后端无需改动**。"新建歌单并添加歌曲" 在 Qt 端 `PlaylistService` 中封装为 `createAndAddToPlaylist(name, musicId)` 内部串行两步调用。

---

### 2.3 后端错误码对账

后端文件:[LikeServiceImpl.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/service/impl/like/LikeServiceImpl.java) · [PlaylistServiceImpl.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/service/impl/playlist/PlaylistServiceImpl.java)

| 业务码 | 含义 | 触发位置 | PRD 文档对齐 |
|--------|------|----------|--------------|
| 2001 | 歌曲不存在 | `LikeServiceImpl.like` | 与 `docs/06_api_design.md` 一致 |
| 3001 | 歌单不存在 | `PlaylistServiceImpl.requireOwn` / `detail` | 与文档一致 |
| 3002 | 歌曲不存在(歌单上下文) | `PlaylistServiceImpl.addTrack` | 文档中 3002 为"已收藏",**实际用于"歌曲不存在"** |
| 3003 | 已存在(歌曲已在歌单) | `PlaylistServiceImpl.addTrack` | 文档中 3003 为"未收藏",**实际用于"已存在"** |
| 3004 | 无权限(非歌单创建者) | `PlaylistServiceImpl.requireOwn` | 文档未定义,**实际新增** |
| 3005 | 曲目数量不匹配 | `PlaylistServiceImpl.reorderTracks` | 文档未定义,**实际新增** |

#### 文档与实现的偏差

`docs/06_api_design.md` 中 3xxx 段定义为"歌单 / 收藏 / 历史",但具体码值与实现存在偏差:
- 文档 3002 = "已收藏" / 实现 3002 = "歌曲不存在(歌单上下文)"
- 文档 3003 = "未收藏" / 实现 3003 = "已存在(歌曲已在歌单)"

**处理方案**:Qt 端 `LikeService` / `PlaylistService` 不依赖具体码值,仅根据 `code != 200` 判断失败,通过 `msg` 字段展示后端错误文案。这样在后端码值演变时 Qt 端无需同步修改。

> 注:此偏差建议后续在 `docs/06_api_design.md` 中修订,但**不在本次右键功能范围内**。

---

## 三、Qt 客户端接口对账

### 3.1 PlayerController 实际接口

Qt 文件:[client-qt-desktop/src/application/PlayerController.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/application/PlayerController.h)

#### 已存在的接口

| 接口 | 签名 | 用途 | PRD 对应 |
|------|------|------|----------|
| `playSong` | `void playSong(const QJsonObject& song)` | 立即播放单曲(清空队列) | "播放"菜单项 |
| `playPlaylist` | `void playPlaylist(const QJsonArray& tracks, int startIndex)` | 播放整个列表 | 已有 |
| `togglePlay` | `void togglePlay()` | 播放/暂停切换 | - |
| `playNext` | `void playNext()` **无参** | 切到队列下一首 | **与 PRD 中的 `playNext(song)` 不同** |
| `playPrev` | `void playPrev()` | 切到队列上一首 | - |
| `clearQueue` | `void clearQueue()` | 清空队列 | - |
| `removeTrack` | `void removeTrack(int index)` | 按索引移除队列项 | - |
| `queueTracks` | `const QVector<Song>& queueTracks() const` | 查询队列 | - |

#### PRD 需要但缺失的接口

| PRD 需求 | 当前状态 | 实施方案 |
|---------|----------|----------|
| `playNext(const QJsonObject& song)` 插入到当前曲之后 | **不存在** | 见下方 3.2 PlaylistQueue 扩展 |
| `appendToQueue(const QJsonObject& song)` 追加到队尾 | **不存在**,但 PlaylistQueue 已有 `append(Song)` | PlayerController 暴露薄封装 `appendToQueue(QJsonObject)` |

#### 关键决策点 D-1

**PlayerController 命名冲突**:已有 `playNext()`(无参,切下一首)与 PRD 中 `playNext(song)`(插入到下一首位置)同名不同义。

**建议方案**:
- 新增 `insertNext(const QJsonObject& song)` - 插入到当前曲之后
- 新增 `appendToQueue(const QJsonObject& song)` - 追加到队尾
- 保留 `playNext()` 不变 - 切到下一首

**替代方案**(待用户选择):重命名 `playNext()` 为 `skipNext()`,腾出 `playNext(song)` 名称。但这会破坏现有调用方,需评估影响范围。

---

### 3.2 PlaylistQueue 实际接口

Qt 文件:[client-qt-desktop/src/domain/PlaylistQueue.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/domain/PlaylistQueue.h)

#### 已存在的接口

| 接口 | 签名 | 用途 |
|------|------|------|
| `setQueue` | `void setQueue(const QVector<Song>& tracks, int startIndex)` | 替换整个队列 |
| `setSingle` | `void setSingle(const Song& song)` | 单曲播放(清空原队列) |
| `append` | `void append(const Song& song)` | 追加到队尾 |
| `clear` | `void clear()` | 清空队列 |
| `removeAt` | `void removeAt(int index)` | 按索引移除 |
| `moveTo` | `void moveTo(int index)` | 移动当前索引 |
| `findSong` | `int findSong(qint64 musicId) const` | 按 musicId 查找 |
| `nextIndex` / `prevIndex` | `int nextIndex(int mode) const` | 按模式计算下一首 |

#### PRD 需要但缺失的接口

| PRD 需求 | 当前状态 | 实施方案 |
|---------|----------|----------|
| 插入到当前曲之后 | **不存在** | 新增 `void insertAfterCurrent(const Song& song)` |

**实施细节**:
```
insertAfterCurrent(song):
  - 若当前索引为 -1(空队列),则 append + moveTo(0)
  - 否则在 m_index + 1 位置插入,m_index 不变
  - 需要去重:若 findSong(song.musicId) >= 0,先 removeAt 旧位置再插入
```

去重策略**待用户确认**(决策点 D-2):
- 方案 A:静默去重(移除旧位置,插入新位置)
- 方案 B:不去重,允许同一首在队列中出现多次
- 方案 C:去重并 Toast 提示"已在队列中,已移动到下一首位置"

---

### 3.3 PlaylistService 实际接口(Qt 端)

Qt 文件:[client-qt-desktop/src/service/playlist/PlaylistService.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/service/playlist/PlaylistService.h)

#### 已存在的接口

| 接口 | 签名 | 信号 |
|------|------|------|
| `loadPlaylists` | `void loadPlaylists()` | `playlistsLoaded(QJsonArray)` |
| `createPlaylist` | `void createPlaylist(const QString& name)` | `playlistCreated(bool, QString)` |
| `triggerSync` | `void triggerSync()` | `syncTriggered(bool)` |
| `pollSyncProgress` | `void pollSyncProgress()` | `syncProgress(int, QString)` / `syncCompleted(int)` |

#### PRD 需要但缺失的接口

| PRD 需求 | 当前状态 | 实施方案 |
|---------|----------|----------|
| `addToPlaylist(playlistId, musicId)` | **不存在** | 新增,对应 POST /playlist/{id}/tracks/{musicId} |
| `removeFromPlaylist(playlistId, musicId)` | **不存在** | 新增,对应 DELETE /playlist/{id}/tracks/{musicId} |
| `createAndAddToPlaylist(name, musicId)` | **不存在** | 新增,内部串行调用 createPlaylist + addToPlaylist |

**新增信号**:
- `addToPlaylistResult(bool success, qint64 playlistId, qint64 musicId, const QString& error)`
- `removeFromPlaylistResult(bool success, qint64 playlistId, qint64 musicId, const QString& error)`
- `createAndAddToPlaylistResult(bool success, qint64 playlistId, const QString& name, const QString& error)`

---

### 3.4 LikeService 现状

**当前 Qt 端不存在 LikeService**。

[LikesWidget.cpp](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/LikesWidget.cpp) 第 36-38 行直接调用 `NetworkService::send()`:
```
NetRequest req = NetRequest::makeGet(0, "/like/my?limit=50", "likes");
m_likesReqId = m_net->send(req);
```

这违反了项目硬约束"RedisSearch、MinIO、第三方接口必须通过 Facade 封装,禁止散落在业务 Service 中"。虽然 NetworkService 不是第三方接口,但收藏逻辑散落在 UI 层不符合"一个 Service 不允许承载多领域逻辑"的反向约束(此处是 UI 承载了 Service 的职责)。

#### LikeService 新增设计(对齐 PRD 第 6.1.2 节)

| 接口 | 签名 | 对应后端 API |
|------|------|--------------|
| `loadLikes` | `void loadLikes(int page=1, int size=50)` | GET /like/my |
| `checkLike` | `void checkLike(qint64 musicId)` | GET /like/check/{musicId} |
| `toggleLike` | `void toggleLike(qint64 musicId, bool liked)` | POST /like/{musicId} 或 DELETE /like/{musicId} |

**新增信号**:
- `likesLoaded(const QJsonArray& songs)`
- `likeChecked(qint64 musicId, bool liked)`
- `likeChanged(qint64 musicId, bool liked)` ← 全局同步信号
- `operationFailed(const QString& error)`

**内部状态**:
- `QHash<qint64, bool> m_likeCache` - UI 层缓存,避免重复 check
- `QHash<qint64, quint64> m_pendingReqs` - 进行中的请求追踪

---

### 3.5 ApplicationContext 已注册组件

Qt 文件:[client-qt-desktop/src/application/ApplicationContext.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/application/ApplicationContext.h)

#### 已注册组件清单

| 组件 | 已注册 | LikeService 需求 |
|------|--------|------------------|
| NetworkService | ✅ | 依赖 |
| AudioEngine | ✅ | - |
| PlayerController | ✅ | - |
| ThemeManager | ✅ | - |
| ImageLoader | ✅ | - |
| HttpClient | ✅ | - |
| DownloadManager | ✅ | - |
| LocalCache | ✅ | - |
| ConfigService | ✅ | - |
| PlaybackStatsService | ✅ | - |
| SyncClient | ✅ | - |
| LocalMusicScanner | ✅ | - |
| AutoUpdater | ✅ | - |
| LocalSearch | ✅ | - |
| OfflineModeManager | ✅ | - |
| MemoryMonitor | ✅ | - |
| PlaybackEventBus | ✅ | - |
| SearchService | ✅ | - |
| **PlaylistService** | ✅ | - |
| LyricCache | ✅ | - |
| **LikeService** | ❌ | **需新增注册** |

#### 实施方案

在 `ApplicationContext::initialize()` 中新增:
- 成员变量 `std::unique_ptr<LikeService> m_likeService`
- 访问器 `LikeService* likeService() const`
- 初始化代码 `m_likeService = std::make_unique<LikeService>(m_networkService.get())`

---

### 3.6 PlaylistDetailWidget 构造函数影响分析

Qt 文件:[client-qt-desktop/src/ui/PlaylistDetailWidget.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/PlaylistDetailWidget.h)

#### 当前构造签名

```
explicit PlaylistDetailWidget(NetworkService* net, ImageLoader* imageLoader,
                              PlayerController* controller, QWidget* parent = nullptr);
```

#### PRD 需要的新增依赖

| 依赖 | 来源 | 用途 |
|------|------|------|
| `PlaylistService*` | ApplicationContext | 添加/移除歌曲到歌单、新建歌单 |
| `LikeService*` | ApplicationContext | 收藏状态查询、切换、全局同步 |

#### 关键决策点 D-3

**构造函数修改方案**:

**方案 A(推荐)**:扩展构造函数签名
```
PlaylistDetailWidget(NetworkService* net, ImageLoader* imageLoader,
                     PlayerController* controller,
                     PlaylistService* playlistService,
                     LikeService* likeService,
                     QWidget* parent = nullptr);
```
- 优点:依赖显式,符合项目"构造函数注入"约定
- 缺点:破坏现有调用方,需同步修改 MainWindow 中的创建代码

**方案 B**:保持构造签名,通过 setter 注入
- 优点:向后兼容
- 缺点:违反"构造函数注入"约定,容易遗漏 setter 调用

**方案 C**:通过 ApplicationContext 全局获取
- 优点:无构造函数改动
- 缺点:违反"显式依赖"原则,隐藏真实依赖关系

**建议采用方案 A**,同步修改 MainWindow 创建逻辑。需检查 MainWindow.cpp 中 PlaylistDetailWidget 的创建位置。

---

## 四、视觉基线对账

### 4.1 PlaylistMenu.cpp 中的 QSS(视觉基线)

Qt 文件:[client-qt-desktop/src/ui/playbar/PlaylistMenu.cpp](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/playbar/PlaylistMenu.cpp) 第 122-177 行

| 视觉项 | 实际值 | PRD 描述 | 一致性 |
|--------|--------|----------|--------|
| 菜单背景 | `rgba(28, 28, 36, 0.96)` | `rgba(28, 28, 36, 0.96)` | ✅ |
| 边框 | `1px solid rgba(255,255,255,0.08)` | `1px solid rgba(255,255,255,0.08)` | ✅ |
| 圆角 | `8px` | `8px` | ✅ |
| padding | `6px` | `6px` | ✅ |
| 文字颜色 | `rgba(255,255,255,0.85)` | `rgba(255,255,255,0.85)` | ✅ |
| 字号 | `13px` | `13px` | ✅ |
| item padding | `8px 20px 8px 14px` | `8px 20px 8px 14px` | ✅ |
| item min-width | `160px` | 未指定 | PRD 需补充 |
| Hover 背景 | `rgba(255, 107, 53, 0.15)` | `rgba(255, 107, 53, 0.15)` | ✅ |
| Hover 文字 | `#FF6B35` | `#FF6B35` | ✅ |
| 分隔线颜色 | `rgba(255,255,255,0.06)` | `rgba(255,255,255,0.06)` | ✅ |
| 分隔线高度 | `1px` | `1px` | ✅ |
| 分隔线边距 | `4px 8px` | `4px 8px` | ✅ |

**结论**:PRD 视觉规范与实际 PlaylistMenu.cpp 完全对齐,可作为 SongContextMenu 的视觉基线。

### 4.2 QSS 注入方式对账

#### 现状

PlaylistMenu.cpp 中 QSS **硬编码在 `contextMenuEvent` 函数内**,通过 `menu.setStyleSheet(...)` 注入。这违反了 PRD 第 5.1 节"QSS 不再硬编码,由 ThemeManager 统一注入"的要求。

#### 关键决策点 D-4

**QSS 注入策略**:

**方案 A**:Phase 1 先硬编码(与 PlaylistMenu 一致),Phase 6 统一抽到 ThemeManager
- 优点:快速落地,与现有视觉基线一致
- 缺点:技术债务,主题切换时菜单不自动跟随

**方案 B(推荐)**:Phase 1 即通过 ThemeManager 注入
- 优点:符合 PRD 要求,主题切换自动跟随
- 缺点:需同步改造 PlaylistMenu.cpp(顺带还债),工作量略增
- 实施细节:在 `theme-dark.qss` / `theme-light.qss` 中新增 `QMenu#songContextMenu` 段落,通过 objectName 隔离样式作用域

**建议采用方案 B**,但**本次只新增 SongContextMenu 的 QSS**,PlaylistMenu.cpp 的改造作为独立还债任务(不在右键功能范围内)。

---

## 五、Toast 组件对账

### 5.1 现状

**Qt 端无统一 Toast 组件**。

Vue 端有 [frontend-vue-web/src/components/Toast.vue](file:///g:/GitLocal/lzjGlobalVideo/frontend-vue-web/src/components/Toast.vue),Qt 端需独立实现。

### 5.2 关键决策点 D-5

**Toast 实现方案**:

**方案 A**:Phase 6 新增独立 `Toast` 组件(参考 Vue 端)
- 位置:`client-qt-desktop/src/ui/widgets/Toast.h/.cpp`
- 接口:`static void show(const QString& msg, int duration=2000)`
- 实现:QFrame + QLabel + QPropertyAnimation(opacity),parent 为 MainWindow,自动定位顶部居中
- 优点:可复用,符合 PRD 第 5.3 节要求
- 缺点:新增组件,需测试

**方案 B**:复用 MainWindow 状态栏 `showMessage()`
- 优点:零新增代码
- 缺点:状态栏位置不显眼,不符合沉浸式体验

**建议采用方案 A**,作为 Phase 6 的独立交付物。Toast 组件独立实现,不与 SongContextMenu 耦合。

---

## 六、沉浸式播放器约束对账

用户强调"沉浸式音乐播放器,不需要太多社区功能"。本节核对 PRD 与此约束的对齐情况。

### 6.1 PRD 已对齐的部分

| PRD 功能 | 是否核心音乐功能 | 评估 |
|---------|------------------|------|
| 播放 / 下一首播放 / 最后播放 | ✅ 核心 | 保留 |
| 收藏 / 取消收藏 | ✅ 核心 | 保留 |
| 添加到歌单 / 新建歌单 | ✅ 核心 | 保留 |
| 查看歌曲信息 | ✅ 核心(元数据) | 保留(P2 优先级) |

### 6.2 PRD 已移除的部分

| 功能 | 原始 PRD | 当前 PRD | 评估 |
|------|---------|---------|------|
| 评论 | 未提及 | 未提及 | ✅ 已移除 |
| 分享 | 未提及 | 未提及 | ✅ 已移除 |
| 社交互动 | 未提及 | 未提及 | ✅ 已移除 |

**结论**:PRD 与沉浸式播放器约束完全对齐,无需裁剪。

### 6.3 建议简化的部分

| PRD 功能 | 建议简化 | 理由 |
|---------|---------|------|
| 歌曲信息对话框(P2) | 可延后至 Phase 8 后,或简化为只显示核心字段(歌名、歌手、专辑、时长) | 沉浸式播放器中用户很少查看完整元数据 |
| 歌单子菜单封面缩略图(P2) | 可延后,子菜单仅显示歌单名 | 减少子菜单加载时间,符合"轻量化"原则 |
| 快捷键支持(P2) | 保留 Enter=播放,Ctrl+→/↓ 可延后 | Enter 是最常用的快捷键 |

---

## 七、Phase 计划调整建议

基于上述对账,对 PRD 第十一节的 Phase 计划提出以下调整建议:

### 7.1 调整后的 Phase 计划

| 阶段 | 任务 | 交付物 | 依赖 |
|------|------|--------|------|
| **Phase 0** | 前置准备(本文档对账完成) | 本文档 + 用户决策确认 | - |
| **Phase 1** | 基础设施 | LikeService 新增 + ApplicationContext 注册 + PlaylistService 扩展(add/remove/createAndAdd) + PlayerController 扩展(insertNext/appendToQueue) + PlaylistQueue 扩展(insertAfterCurrent) | Phase 0 |
| **Phase 2** | 菜单框架 + 播放控制 | SongContextMenu 类骨架 + 播放/下一首/最后播放三个菜单项 + PlaylistDetailWidget 集成 customContextMenuRequested | Phase 1 |
| **Phase 3** | 收藏功能 | SongContextMenu 收藏/取消收藏项 + LikeService 全局同步信号 + LikesWidget 重构为通过 LikeService 取数 | Phase 1, 2 |
| **Phase 4** | 歌单功能 | SongContextMenu 添加到歌单子菜单 + 新建歌单对话框 + 歌单缓存 + ✓ 标记 | Phase 1, 2 |
| **Phase 5** | Toast 组件 + 交互反馈 | Toast 组件实现 + 所有操作的 Toast 反馈接入 | Phase 2, 3, 4 |
| **Phase 6** | 视觉与动画 | QSS 通过 ThemeManager 注入 + 菜单淡入淡出动画 + 智能位置避让 + 防抖 | Phase 2-5 |
| **Phase 7** | 歌曲信息对话框(可选) | SongInfoDialog 实现 | Phase 2 |
| **Phase 8** | 联调测试 | 功能测试 + 边界测试 + 性能测试 + Bug 修复 | Phase 1-7 |
| **Phase 9** | 复用推广(可选) | SearchWidget / HistoryWidget / LocalMusicWidget 接入 SongContextMenu | Phase 8 |

### 7.2 关键变化

1. **新增 Phase 0**:本对账文档作为前置阶段,需用户确认决策点后方可进入 Phase 1
2. **Phase 1 扩展**:原 PRD 的 Phase 1 仅"基础菜单框架",实际还需完成 LikeService / PlaylistService / PlayerController / PlaylistQueue 的接口扩展,否则后续 Phase 无法推进
3. **Toast 独立为 Phase 5**:原 PRD 中 Toast 是 Phase 6(交互优化)的一部分,现独立为 Phase 5,因为多个 Phase 都需要 Toast 反馈
4. **Phase 7 标记为可选**:歌曲信息对话框优先级 P2,沉浸式播放器中可延后

### 7.3 实施状态（2026-07-16 更新）

| 阶段 | 状态 | 交付物摘要 |
|------|------|-----------|
| **Phase 0** | ✅ 完成 | 本对账文档 + 8 个决策点确认 |
| **Phase 1** | ✅ 完成 | LikeService Facade + PlaylistService 扩展 + PlayerController 扩展 + PlaylistQueue::insertAfterCurrent (D-2-C) |
| **Phase 2** | ✅ 完成 | SongContextMenu 类骨架 + 播放/下一首/队尾 + customContextMenuRequested 集成 |
| **Phase 3** | ✅ 完成 | 收藏/取消收藏切换 + LikeService 全局同步 + LikesWidget 重构 |
| **Phase 4** | ✅ 完成 | 添加到歌单子菜单 + 新建歌单 + **从歌单移除** (PlaylistService::removeFromPlaylist + PlaylistModel::removeByMusicId QAIM 契约) |
| **Phase 5** | ✅ 完成 | SCToastWidget 接入所有 7 个操作反馈 (likeChanged/operationFailed/addToPlaylistResult/createAndAddToPlaylistResult/removeFromPlaylistResult/queueToastRequested) |
| **Phase 6** | ✅ 完成 | D-4-B 完整实现: SongContextMenu 解耦 ThemeManager, QSS 通过 theme-*.qss 的 QMenu#songContextMenu 段全局注入 |
| **Phase 7** | ⏸ 延后 | D-7-B: 歌曲信息对话框延后（沉浸式播放器优先级低） |
| **Phase 8** | ✅ 完成 | 3 个 Qt Test 目标 (tst_playlistmodel/tst_playlistqueue/tst_songcontextmenu), 50 个测试用例全部通过 + qt-cpp-review 审查通过 |
| **Phase 9** | 🔜 可选 | SearchWidget/HistoryWidget 接入 SongContextMenu（后续迭代） |

### 7.4 Phase 8 测试与代码审查详情

**测试基础设施**:
- `tests/CMakeLists.txt`: 3 个测试目标, windeployqt POST_BUILD 自动部署 Qt6Testd.dll
- `tests/unit/tst_playlistmodel.cpp`: 16 个用例 (QAIM 契约 + removeByMusicId)
- `tests/unit/tst_playlistqueue.cpp`: 17 个用例 (insertAfterCurrent D-2-C 去重)
- `tests/unit/tst_songcontextmenu.cpp`: 17 个用例 (信号发射 + 菜单结构)

**qt-cpp-review 审查结果** (6 agent 并行 + 确定性 lint):
- Model Contracts: ✅ 无违规
- Thread Safety: ✅ 所有 Service→Widget 连接使用 Qt::QueuedConnection
- API & C++ Correctness: ✅ 无违规
- Error Handling: ✅ 所有守卫完整 (musicId<=0 / m_model null / 跨歌单保护)
- Ownership & Lifecycle: 修复 1 项 (D-001: QMenu::clear() 子菜单泄漏)
- Performance & Quality: 修复 4 项 (D-003 COW detach / D-005 COW 深拷贝 / D-006 缓存过期 / D-009 冗余 setEnabled)

**审查后修复的 5 个问题**:
1. **D-001** [HIGH 92/100]: `SongContextMenu::rebuildActions()` 的 `QMenu::clear()` 不删除 `addMenu()` 创建的子菜单 → 添加 `qDeleteAll(findChildren<QMenu*>(..., Qt::FindDirectChildrenOnly))` 在 `clear()` 前
2. **D-005** [HIGH 88/100]: `PlaylistModel::removeByMusicId` 的 `const QJsonArray tracks = m_tracks;` 浅拷贝导致 `removeAt` 触发深拷贝 detach → 改为 `const QJsonArray& tracks = m_tracks;`
3. **D-003** [MEDIUM 90/100]: `onRemoveFromPlaylistResult` 的 `m_playlistData["tracks"]` 非常量 operator[] 触发 COW detach → 改为 `m_playlistData.value("tracks")`
4. **D-006** [MEDIUM 85/100]: `onDragReorder` 未同步 `m_playlistData["tracks"]` 缓存 → 排序后同步赋值
5. **D-009** [TRIVIAL 80/100]: `removeFromPlaylistAct->setEnabled(true)` 冗余（QAction 默认 enabled）→ 删除

---

## 八、关键决策点汇总

以下决策点需用户确认后方可进入 Phase 1 实施:

### D-1:PlayerController 命名冲突

**问题**:已有 `playNext()`(无参,切下一首)与 PRD 中 `playNext(song)`(插入到下一首位置)同名不同义。

**选项**:
- **D-1-A(推荐)**:新增 `insertNext(song)` + `appendToQueue(song)`,保留 `playNext()` 不变
- D-1-B:重命名 `playNext()` 为 `skipNext()`,腾出 `playNext(song)` 名称(破坏性变更)

### D-2:PlaylistQueue 插入去重策略

**问题**:`insertAfterCurrent(song)` 时,若歌曲已在队列中,如何处理?

**选项**:
- D-2-A:静默去重(移除旧位置,插入新位置)
- D-2-B:不去重,允许重复
- **D-2-C(推荐)**:去重并 Toast 提示"已在队列中,已移动到下一首位置"

### D-3:PlaylistDetailWidget 构造函数修改

**问题**:需新增 PlaylistService 和 LikeService 依赖,如何注入?

**选项**:
- **D-3-A(推荐)**:扩展构造函数签名(破坏现有调用方,需同步改 MainWindow)
- D-3-B:通过 setter 注入(向后兼容,违反构造函数注入约定)
- D-3-C:通过 ApplicationContext 全局获取(隐藏依赖,违反显式依赖原则)

### D-4:QSS 注入方式

**问题**:SongContextMenu 的 QSS 如何管理?

**选项**:
- D-4-A:Phase 1 先硬编码,Phase 6 抽到 ThemeManager(技术债务)
- **D-4-B(推荐)**:Phase 1 即通过 ThemeManager 注入(新增 QSS 段落,objectName 隔离)

### D-5:Toast 组件实现

**问题**:Qt 端无统一 Toast,如何实现?

**选项**:
- **D-5-A(推荐)**:Phase 5 新增独立 Toast 组件(参考 Vue 端 Toast.vue)
- D-5-B:复用 MainWindow 状态栏(体验差)

### D-6:LikesWidget 重构范围

**问题**:Phase 3 抽取 LikeService 时,是否顺带重构 LikesWidget?

**选项**:
- **D-6-A(推荐)**:顺带重构 LikesWidget 为通过 LikeService 取数(还债,符合 Facade 约束)
- D-6-B:仅新增 LikeService,LikesWidget 保持现状(技术债务)

### D-7:歌曲信息对话框优先级

**问题**:SongInfoDialog(P2)是否在本次右键功能中实现?

**选项**:
- D-7-A:本次实现(Phase 7)
- **D-7-B(推荐)**:延后至独立任务,本次仅保留菜单项占位(点击后 Toast "功能开发中")
- 理由:沉浸式播放器中用户很少查看完整元数据,可延后

### D-8:歌单子菜单封面缩略图

**问题**:歌单子菜单是否显示歌单封面缩略图?

**选项**:
- D-8-A:显示(需调用 ImageLoader,增加加载时间)
- **D-8-B(推荐)**:本次仅显示歌单名,封面延后(P2)
- 理由:符合"轻量化"原则,减少子菜单加载时间

---

## 九、风险评估

| 风险 | 概率 | 影响 | 缓解措施 |
|------|------|------|----------|
| PlaylistDetailWidget 构造函数变更未同步 MainWindow | 中 | 编译错误 | Phase 1 同步检查 MainWindow.cpp 中所有 PlaylistDetailWidget 创建位置 |
| LikeService 全局同步信号未连接所有页面 | 中 | 收藏状态不一致 | Phase 3 列出所有需连接的页面清单(LikesWidget / PlaylistDetailWidget / PlaylistTrackRow) |
| PlaylistQueue::insertAfterCurrent 去重逻辑引发歧义 | 低 | 用户困惑 | 采用 D-2-C 方案,Toast 明确提示 |
| QSS 通过 ThemeManager 注入后,与 PlaylistMenu.cpp 样式不一致 | 低 | 视觉不一致 | objectName 隔离,SongContextMenu 独立样式段落 |
| 后端 API 路径单复数差异导致 Qt 端请求 404 | 低 | 功能不可用 | 本对账文档已明确所有实际路径,实施时严格按本文档 |

---

## 十、下一步行动

1. **用户确认第八节的所有决策点(D-1 ~ D-8)**
2. **用户确认后,进入 Phase 1 实施**:
   - 新增 LikeService 并注册到 ApplicationContext
   - 扩展 PlaylistService(addToPlaylist / removeFromPlaylist / createAndAddToPlaylist)
   - 扩展 PlayerController(insertNext / appendToQueue)
   - 扩展 PlaylistQueue(insertAfterCurrent)
   - 修改 PlaylistDetailWidget 构造函数(若选 D-3-A)
3. **Phase 1 完成后,进入 Phase 2(菜单框架)**,开始 SongContextMenu 类骨架实现

---

## 附录 A:后端 API 完整清单(快速参考)

### 收藏(前缀 /api/like)

```
GET    /api/like/my                          # 收藏列表(推荐 Qt 端使用)
GET    /api/like?page=1&size=20              # 收藏列表分页
GET    /api/like/check/{musicId}             # 查询收藏状态
POST   /api/like/{musicId}                   # 收藏
DELETE /api/like/{musicId}                   # 取消收藏
```

### 歌单(前缀 /api/playlist)

```
GET    /api/playlist                         # 用户歌单列表
GET    /api/playlist/my                      # 同上(Qt 兼容别名)
GET    /api/playlist/{id}                    # 歌单详情(含 tracks)
POST   /api/playlist                         # 创建歌单 {name, cover?, description?}
PUT    /api/playlist/{id}?name=&cover=&description=  # 更新歌单元数据
DELETE /api/playlist/{id}                    # 删除歌单
POST   /api/playlist/{id}/tracks/{musicId}   # 添加歌曲到歌单
DELETE /api/playlist/{id}/tracks/{musicId}   # 从歌单移除歌曲
POST   /api/playlist/{id}/tracks/reorder     # 歌单内排序 {trackIds: []}
```

---

## 附录 B:Qt 客户端需新增/扩展的接口清单

### LikeService(新增)

```
新建文件:src/service/like/LikeService.h
         src/service/like/LikeService.cpp

接口:
  void loadLikes(int page=1, int size=50)
  void checkLike(qint64 musicId)
  void toggleLike(qint64 musicId, bool liked)

信号:
  void likesLoaded(const QJsonArray& songs)
  void likeChecked(qint64 musicId, bool liked)
  void likeChanged(qint64 musicId, bool liked)
  void operationFailed(const QString& error)
```

### PlaylistService(扩展)

```
现有文件:src/service/playlist/PlaylistService.h
         src/service/playlist/PlaylistService.cpp

新增接口:
  void addToPlaylist(qint64 playlistId, qint64 musicId)
  void removeFromPlaylist(qint64 playlistId, qint64 musicId)
  void createAndAddToPlaylist(const QString& name, qint64 musicId)

新增信号:
  void addToPlaylistResult(bool success, qint64 playlistId, qint64 musicId, const QString& error)
  void removeFromPlaylistResult(bool success, qint64 playlistId, qint64 musicId, const QString& error)
  void createAndAddToPlaylistResult(bool success, qint64 playlistId, const QString& name, const QString& error)
```

### PlayerController(扩展)

```
现有文件:src/application/PlayerController.h
         src/application/PlayerController.cpp

新增接口(若选 D-1-A):
  void insertNext(const QJsonObject& song)     # 插入到当前曲之后
  void appendToQueue(const QJsonObject& song)  # 追加到队尾
```

### PlaylistQueue(扩展)

```
现有文件:src/domain/PlaylistQueue.h

新增接口:
  void insertAfterCurrent(const Song& song)    # 插入到当前索引之后
```

### ApplicationContext(扩展)

```
现有文件:src/application/ApplicationContext.h
         src/application/ApplicationContext.cpp

新增:
  成员变量:std::unique_ptr<LikeService> m_likeService
  访问器:LikeService* likeService() const
  初始化:m_likeService = std::make_unique<LikeService>(m_networkService.get())
```

### PlaylistDetailWidget(修改构造函数,若选 D-3-A)

```
现有文件:src/ui/PlaylistDetailWidget.h
         src/ui/PlaylistDetailWidget.cpp

构造函数变更:
  旧:PlaylistDetailWidget(NetworkService*, ImageLoader*, PlayerController*, QWidget*)
  新:PlaylistDetailWidget(NetworkService*, ImageLoader*, PlayerController*,
                          PlaylistService*, LikeService*, QWidget*)

新增成员:
  QPointer<SongContextMenu> m_contextMenu
  PlaylistService* m_playlistService
  LikeService* m_likeService
```

### SongContextMenu(新增)

```
新建文件:src/ui/widgets/SongContextMenu.h
         src/ui/widgets/SongContextMenu.cpp

详见 PRD 第 6.1.1 节
```

### Toast(新增,若选 D-5-A)

```
新建文件:src/ui/widgets/Toast.h
         src/ui/widgets/Toast.cpp

接口:
  static void show(const QString& msg, int duration=2000)
  static void showInfo(const QString& msg)
  static void showSuccess(const QString& msg)
  static void showError(const QString& msg)
```

---

## 附录 C:文件变更影响范围

### 新增文件(7 个)

| 文件 | 阶段 |
|------|------|
| `src/service/like/LikeService.h` | Phase 1 |
| `src/service/like/LikeService.cpp` | Phase 1 |
| `src/ui/widgets/SongContextMenu.h` | Phase 2 |
| `src/ui/widgets/SongContextMenu.cpp` | Phase 2 |
| `src/ui/widgets/Toast.h` | Phase 5 |
| `src/ui/widgets/Toast.cpp` | Phase 5 |
| `src/ui/widgets/SongInfoDialog.h` + `.cpp` | Phase 7(可选) |

### 修改文件(8 个)

| 文件 | 阶段 | 变更类型 |
|------|------|----------|
| `src/application/ApplicationContext.h` | Phase 1 | 新增 LikeService 成员 + 访问器 |
| `src/application/ApplicationContext.cpp` | Phase 1 | 新增 LikeService 初始化 |
| `src/service/playlist/PlaylistService.h` | Phase 1 | 新增 3 个接口 + 3 个信号 |
| `src/service/playlist/PlaylistService.cpp` | Phase 1 | 实现 3 个新接口 |
| `src/application/PlayerController.h` | Phase 1 | 新增 2 个接口 |
| `src/application/PlayerController.cpp` | Phase 1 | 实现 2 个新接口 |
| `src/domain/PlaylistQueue.h` | Phase 1 | 新增 insertAfterCurrent |
| `src/ui/PlaylistDetailWidget.h` | Phase 2 | 修改构造函数 + 新增成员 |
| `src/ui/PlaylistDetailWidget.cpp` | Phase 2 | 集成 customContextMenuRequested |
| `src/ui/MainWindow.cpp` | Phase 2 | 同步修改 PlaylistDetailWidget 创建代码 |
| `src/ui/LikesWidget.h` | Phase 3 | 改为通过 LikeService 取数(若选 D-6-A) |
| `src/ui/LikesWidget.cpp` | Phase 3 | 同上 |
| `res/theme/theme-dark.qss` | Phase 6 | 新增 QMenu#songContextMenu 段落 |
| `res/theme/theme-light.qss` | Phase 6 | 同上 |
| `CMakeLists.txt` | Phase 1/2/5 | 添加新源文件 |

---

**文档结束**。请用户确认第八节决策点(D-1 ~ D-8)后,方可进入 Phase 1 实施。
