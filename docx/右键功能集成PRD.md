# 歌单详情页 - 歌曲右键菜单功能 PRD

| 项 | 内容 |
|----|------|
| 文档版本 | v1.0 |
| 文档状态 | Draft - 待评审 |
| 作者 | - |
| 创建日期 | 2026-07-16 |
| 评审日期 | 待定 |
| 代码入口 | `client-qt-desktop/src/ui/PlaylistDetailWidget` |
| 关联模块 | `PlayerController` / `PlaylistService` / `NetworkService` / `ApplicationContext` |
| 关联文档 | `docx/SonicCoreRadio Qt PRD.md`、`docs/03_module_specification.md`、`docs/04_ui_specification.md` |

---

## 一、概述

### 1.1 背景

当前 SonicCoveradio 桌面客户端的歌单详情页(`PlaylistDetailWidget`)已实现歌曲列表展示与双击播放,但缺少右键菜单交互能力,用户无法高效地对单首歌曲执行"下一首播放 / 加入队列 / 收藏 / 添加到歌单 / 查看信息"等操作。

播放队列侧已存在 `PlaylistTrackRow::contextMenuEvent`(位于 [PlaylistMenu.cpp](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/playbar/PlaylistMenu.cpp)),其样式与交互模式可作为本功能的视觉与代码基线,但二者菜单项集合不同,不可直接复用同一 `QMenu` 实例。

### 1.2 目标

为 `PlaylistDetailWidget` 的歌曲列表添加右键菜单,提供沉浸式音乐播放器所需的核心操作能力,同时满足以下硬约束:

- 复用现有 `ApplicationContext` 依赖注入体系,禁止使用单例或全局静态管理
- 复用 `PlayerController`、`PlaylistService`、`NetworkService`、`ImageLoader`、`ThemeManager`
- 与现有 `PlaylistTrackRow` 右键菜单的视觉风格保持一致(同主题色 `#FF6B35`)
- 不引入 God Object,菜单组件职责单一,可单元测试

### 1.3 设计原则

| 原则 | 说明 |
|------|------|
| 沉浸式 | 菜单风格与播放器主题深度融合,不干扰音乐欣赏体验 |
| 轻量化 | 仅提供播放核心操作,去除社交、评论等非核心功能 |
| 高效率 | 快捷键支持,减少鼠标移动距离 |
| 一致性 | 与 `PlaylistTrackRow` 右键菜单共用 QSS token、动画曲线、字号 |
| 可复用 | 菜单组件可在 `SearchWidget`、`LikesWidget`、`HistoryWidget` 等场景复用 |

### 1.4 术语

| 术语 | 含义 |
|------|------|
| `SongContextMenu` | 本 PRD 新增的右键菜单组件类 |
| `PlaylistDetailWidget` | 已存在的歌单详情页主容器 |
| `PlaylistTrackRow` | 播放队列面板中的曲目行(已有右键菜单,作为视觉基线) |
| `ApplicationContext` | 应用依赖注入容器 |
| 当前播放队列 | `PlayerController` 内部由 `PlaylistQueue` 维护的播放队列 |

### 1.5 范围

**包含**:
- 在 `PlaylistDetailWidget` 歌曲列表上右键弹出的菜单
- 播放控制、收藏、添加到歌单、查看歌曲信息四组功能
- 子菜单、Toast 提示、智能定位、动画、快捷键

**不包含**:
- 修改 `PlaylistTrackRow`(播放队列面板)的右键菜单(后续可复用本组件统一)
- 批量操作(多选右键)
- 拖拽到歌单的交互(已有拖拽排序能力)

---

## 二、需求分析

### 2.1 用户故事

| ID | 角色 | 故事 | 优先级 |
|----|------|------|--------|
| US-01 | 听歌用户 | 我想右键直接播放某首歌,而不是双击(避免触发列表滚动) | P0 |
| US-02 | 听歌用户 | 我想把歌曲插入到当前播放列表的下一首位置 | P0 |
| US-03 | 听歌用户 | 我想把歌曲追加到播放队列末尾 | P0 |
| US-04 | 听歌用户 | 我想快速收藏/取消收藏歌曲 | P0 |
| US-05 | 听歌用户 | 我想把歌曲添加到我已有的某个歌单 | P1 |
| US-06 | 听歌用户 | 我想在添加到歌单时直接新建歌单 | P1 |
| US-07 | 听歌用户 | 我想查看歌曲的完整元信息(时长、码率、文件大小等) | P2 |
| US-08 | 听歌用户 | 我希望菜单弹出位置不会超出屏幕边缘 | P1 |
| US-09 | 听歌用户 | 我希望快速连续右键不会出现多个菜单 | P1 |

### 2.2 功能需求清单

| ID | 需求 | 优先级 |
|----|------|--------|
| FR-01 | 在歌曲列表项右键弹出菜单 | P0 |
| FR-02 | 菜单项"播放":立即播放该曲,清空当前队列并从此曲开始 | P0 |
| FR-03 | 菜单项"下一首播放":插入到当前播放曲之后 | P0 |
| FR-04 | 菜单项"最后播放":追加到当前播放队列末尾 | P0 |
| FR-05 | 菜单项"收藏"/"取消收藏":状态切换,与全局收藏状态同步 | P0 |
| FR-06 | 菜单项"添加到歌单":展开子菜单显示用户所有歌单 | P1 |
| FR-07 | 子菜单项点击立即添加,Toast 提示"已添加到 [歌单名]" | P1 |
| FR-08 | 子菜单底部固定"新建歌单"项,弹出对话框输入名称 | P1 |
| FR-09 | 菜单项"查看歌曲信息":弹出模态对话框 | P2 |
| FR-10 | 菜单智能避让屏幕边缘 | P1 |
| FR-11 | 200ms 内重复右键只响应一次 | P1 |
| FR-12 | 快捷键:Enter=播放、Ctrl+→=下一首、Ctrl+↓=最后播放 | P2 |
| FR-13 | 所有操作有 Toast 反馈(播放除外,静默) | P0 |
| FR-14 | 中英文国际化 | P1 |

### 2.3 非功能需求

| 维度 | 指标 |
|------|------|
| 首次打开菜单 | < 100ms |
| 复用菜单二次打开 | < 30ms |
| 歌单子菜单展开(10 个歌单) | < 150ms |
| 菜单打开时内存增量 | < 1MB |
| 反复打开/关闭 100 次 | 无内存泄漏 |
| 收藏状态多页面一致性 | 收藏变更后 200ms 内所有页面同步 |
| 主题切换 | 菜单跟随主题切换,无需重启 |

---

## 三、系统架构与集成点

### 3.1 架构分层

```
┌──────────────────────────────────────────────────────────────┐
│  UI 层                                                        │
│  ┌────────────────────────┐    ┌──────────────────────────┐  │
│  │ PlaylistDetailWidget  │    │  SongContextMenu (新)   │  │
│  │  └ QListView           │───▶│  : public QMenu          │  │
│  │  └ PlaylistDelegate    │    │  └ SongInfoDialog (新)  │  │
│  │  └ PlaylistModel       │    │  └ AddToPlaylistSubMenu │  │
│  └────────────────────────┘    └──────────────────────────┘  │
└───────────────┬──────────────────────────┬───────────────────┘
                │ signals                  │ signals
┌───────────────▼──────────────────────────▼───────────────────┐
│  Application 层                                               │
│  ┌────────────────┐  ┌─────────────────┐  ┌───────────────┐  │
│  │ PlayerController│  │ PlaylistService │  │ LikeService  │  │
│  │ (已存在)        │  │  (已存在)       │  │  (新增,薄层) │  │
│  └────────────────┘  └─────────────────┘  └───────────────┘  │
└───────────────┬──────────────────────────┬───────────────────┘
                │                          │
┌───────────────▼──────────────────────────▼───────────────────┐
│  Infrastructure 层                                            │
│  ┌────────────────┐  ┌─────────────────┐  ┌───────────────┐  │
│  │ NetworkService │  │   ImageLoader   │  │ ThemeManager │  │
│  └────────────────┘  └─────────────────┘  └───────────────┘  │
└──────────────────────────────────────────────────────────────┘
```

### 3.2 与现有组件的集成关系

| 现有组件 | 集成方式 |
|----------|----------|
| `ApplicationContext` | 新组件通过构造注入获取依赖,不直接持有单例 |
| `PlaylistDetailWidget` | 在 `QListView::customContextMenuRequested` 信号触发处创建 `SongContextMenu` 并 `exec` |
| `PlayerController` | 调用 `playSong` / `playPlaylist` / `playNext` / `playLast` 等已有接口 |
| `PlaylistService` | 调用 `loadPlaylists` 获取用户歌单列表(已有);新增 `addToPlaylist` / `createAndAddToPlaylist` 接口 |
| `NetworkService` | 收藏接口经新增的 `LikeService` 薄层封装,不直接散落在 UI 中(符合 Facade 约束) |
| `ImageLoader` | 子菜单中可显示歌单封面缩略图(可选,P2) |
| `ThemeManager` | QSS token 统一管理,主题切换时菜单自动跟随 |

### 3.3 不破坏现有约束

| 项目硬约束 | 本 PRD 应对 |
|------------|-------------|
| 禁止全局/静态单例 | `LikeStateManager` 改为 `LikeService`,通过 `ApplicationContext` 注入 |
| Qt 动画成员变量用 `QPointer` | `SongContextMenu`、`SongInfoDialog` 内动画对象使用 `QPointer<QPropertyAnimation>` |
| 动画对象禁止 `DeleteWhenStopped + 手动 delete` | 仅用 `QPointer` 持有,或仅 `setParent(this)` 由父对象接管 |
| 避免 God Object | 菜单组件只负责"构建菜单 + 发信号",不承载业务逻辑 |
| 一个 Service 不允许承载多领域逻辑 | 收藏、歌单、播放分属三个独立 Service |
| DTO/VO/Entity 完全隔离 | 菜单内部使用 `QJsonObject`(传输 DTO),Service 层做转换 |
| Qt 客户端通过 `ApplicationContext` 做依赖注入 | 新组件构造函数显式声明所需依赖 |

---

## 四、功能详细设计

### 4.1 菜单触发

| 项 | 说明 |
|----|------|
| 触发方式 | 在 `PlaylistDetailWidget` 的 `QListView` 上右键单击 |
| 实现方式 | `QListView::setContextMenuPolicy(Qt::CustomContextMenu)` + `customContextMenuRequested(QPoint)` 信号 |
| 触发对象 | 单个歌曲条目(通过 `indexAt(pos)` 解析为 `QJsonObject`) |
| 菜单位置 | 鼠标点击位置(智能避让屏幕边缘) |
| 交互反馈 | 菜单淡入动画(150ms),对应行高亮(由 `PlaylistDelegate` 标记) |
| 防抖 | 200ms 内重复右键只响应一次 |

### 4.2 菜单项定义

```
┌─────────────────────────────┐
│  ▶  播放                    │  ← 立即播放该歌曲
│  ⏭  下一首播放              │  ← 插入到当前播放列表的下一首
│  ⏹  最后播放                │  ← 添加到播放列表末尾
│─────────────────────────────│
│  ❤  收藏                    │  ← 未收藏时显示(已收藏显示"取消收藏")
│  📋  添加到歌单             │  ← 展开子菜单
│    ├── ✓ 歌单名称1          │  ← 当前歌曲已在该歌单中,显示 ✓
│    ├──    歌单名称2          │
│    ├──    歌单名称3          │
│    └──    ＋ 新建歌单        │
│─────────────────────────────│
│  ℹ  查看歌曲信息            │  ← 弹出歌曲信息对话框
└─────────────────────────────┘
```

### 4.3 菜单项详细说明

#### 4.3.1 播放控制组

| 菜单项 | 图标 | 快捷键 | 功能描述 |
|--------|------|--------|----------|
| 播放 | ▶ | Enter | 立即播放该歌曲,清空当前播放队列并从此曲开始 |
| 下一首播放 | ⏭ | Ctrl+→ | 将歌曲插入到当前播放列表的下一首位置(紧跟当前播放曲目之后) |
| 最后播放 | ⏹ | Ctrl+↓ | 将歌曲追加到当前播放列表的末尾 |

**对应 PlayerController 调用**:
- 播放:`PlayerController::playSong(song)`(已存在)
- 下一首播放:需在 `PlayerController` 新增 `playNext(const QJsonObject& song)`(插入到下一首位置)
- 最后播放:需在 `PlayerController` 新增 `appendToQueue(const QJsonObject& song)`(追加到队尾)

> 注:若 `PlayerController` 当前已有等价接口,直接复用;否则在 Phase 2 扩展,保持单一职责。

#### 4.3.2 收藏与歌单组

| 菜单项 | 图标 | 功能描述 | 状态切换 |
|--------|------|----------|----------|
| 收藏 | ❤ | 将歌曲添加到"我喜欢的音乐" | 未收藏时显示 |
| 取消收藏 | 💔 | 从"我喜欢的音乐"中移除 | 已收藏时显示 |
| 添加到歌单 | 📋 | 展开子菜单显示用户所有歌单 | 始终显示 |

**歌单子菜单行为**:
- 显示用户创建的所有歌单列表(按更新时间倒序)
- 当前歌曲已在某歌单中时,该歌单项显示 `✓` 标记,点击则从该歌单移除
- 点击未选中的歌单项立即添加,Toast 提示"已添加到 [歌单名]"
- 点击已选中的歌单项移除,Toast 提示"已从 [歌单名] 移除"
- 底部固定显示"新建歌单"选项,弹出 `QInputDialog` 输入名称,创建成功后自动添加该歌曲
- 子菜单懒加载:仅在鼠标 hover 到"添加到歌单"项时触发 `PlaylistService::loadPlaylists()`,结果缓存 5 分钟

**收藏状态同步**:
- 收藏变更后 `LikeService` 发出 `likeChanged(int songId, bool liked)` 信号
- `LikesWidget`、`PlaylistDetailWidget`、`PlaylistTrackRow` 均连接该信号,200ms 内完成 UI 同步

#### 4.3.3 信息组

| 菜单项 | 图标 | 功能描述 |
|--------|------|----------|
| 查看歌曲信息 | ℹ | 弹出模态对话框显示歌曲完整信息 |

**歌曲信息对话框内容**:

```
歌曲名称:XXX
歌手:XXX
专辑:XXX
时长:03:25
码率:320kbps
文件大小:9.8 MB
添加时间:2026-07-15
```

> 对话框为 `SongInfoDialog`(新建,继承 `QDialog`),使用 `QVBoxLayout` + `QFormLayout`,主题样式与 `LoginWidget` 一致。

---

## 五、交互与视觉规范

### 5.1 视觉设计(深色主题,与现有 `PlaylistTrackRow` 菜单保持一致)

```
┌─────────────────────────────────────────────────┐
│ 菜单容器 (SongContextMenu)                      │
│ ├─ 背景: rgba(28, 28, 36, 0.96)               │ ← 与 PlaylistMenu.cpp 一致
│ ├─ 圆角: 8px                                    │
│ ├─ 边框: 1px solid rgba(255,255,255,0.08)      │
│ ├─ 阴影: 0 8px 32px rgba(0,0,0,0.6)            │
│ └─ padding: 6px                                 │
│                                                 │
│ 菜单项 (高度: 34px)                            │
│ ├─ 文字颜色: rgba(255,255,255,0.85)           │
│ ├─ 字体: 13px, 400 weight                      │
│ ├─ 内边距: 8px 20px 8px 14px                   │
│ ├─ 图标间距: 12px                               │
│ ├─ Hover背景: rgba(255, 107, 53, 0.15)        │ ← 主题色 #FF6B35
│ └─ Hover文字: #FF6B35                          │
│                                                 │
│ 分隔线                                          │
│ ├─ 颜色: rgba(255,255,255,0.06)                │
│ └─ 高度: 1px, 边距: 4px 8px                    │
│                                                 │
│ 快捷操作提示 (底部,可选)                       │
│ ├─ 文字: "快捷键: Enter 播放"                 │
│ ├─ 颜色: #666666                                │
│ └─ 字号: 11px                                   │
└─────────────────────────────────────────────────┘
```

> **样式来源**:QSS 不再硬编码在 `SongContextMenu::contextMenuEvent` 中,而是由 `ThemeManager` 统一注入(参考 `theme-dark.qss` / `theme-light.qss` 中的 `QMenu` 段落),确保主题切换时菜单自动跟随。

### 5.2 动画效果

| 动画 | 时长 | 曲线 | 实现要求 |
|------|------|------|----------|
| 菜单淡入 | 150ms | ease-out | `QPointer<QPropertyAnimation>` 操控 `windowOpacity` |
| 菜单淡出 | 100ms | ease-in | 由 `aboutToHide` 信号触发 |
| 菜单项 Hover | 50ms | linear | QSS `:selected` 伪状态 |
| 子菜单展开 | 200ms | ease-out | `QMenu` 原生 + 自定义 opacity 动画 |

> **工程约束**:动画对象必须用 `QPointer` 持有;严禁 `DeleteWhenStopped` + 手动 `delete` 组合。

### 5.3 交互反馈

| 操作 | 视觉反馈 | Toast 提示 |
|------|----------|------------|
| 点击"播放" | 菜单关闭,播放器开始播放 | 无(静默播放) |
| 点击"下一首播放" | 菜单关闭 | "已添加到下一首" |
| 点击"最后播放" | 菜单关闭 | "已添加到播放列表" |
| 收藏 | 图标切换,菜单关闭 | "已收藏" |
| 取消收藏 | 图标切换,菜单关闭 | "已取消收藏" |
| 添加到歌单 | 菜单关闭 | "已添加到 [歌单名]" |
| 从歌单移除 | 菜单关闭 | "已从 [歌单名] 移除" |
| 新建歌单 | 弹出 `QInputDialog` | "歌单 [名] 已创建并添加歌曲" |
| 网络请求中 | 菜单项右侧显示 Loading spinner | - |
| 操作失败 | - | "操作失败,请重试" |

> **Toast 实现**:复用现有 `Toast` 提示组件(Vue 端为 `components/Toast.vue`,Qt 端需在 `MainWindow` 状态栏或浮层提示;若 Qt 端尚无统一 Toast,本 PRD 顺带补齐)。

---

## 六、技术实现设计

### 6.1 核心类设计

#### 6.1.1 `SongContextMenu`

```cpp
#pragma once
#include <QMenu>
#include <QJsonObject>
#include <QJsonArray>
#include <QPointer>

class PlayerController;
class PlaylistService;
class LikeService;
class NetworkService;
class ImageLoader;
class ThemeManager;

class SongContextMenu : public QMenu
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SongContextMenu)

public:
    explicit SongContextMenu(PlayerController* player,
                             PlaylistService* playlistService,
                             LikeService* likeService,
                             ImageLoader* imageLoader,
                             ThemeManager* themeManager,
                             QWidget* parent = nullptr);
    ~SongContextMenu() override;

    void setSong(const QJsonObject& song);
    void setSourcePlaylistId(qint64 playlistId);

signals:
    // 播放控制
    void playNowRequested(const QJsonObject& song);
    void playNextRequested(const QJsonObject& song);
    void playLastRequested(const QJsonObject& song);

    // 收藏
    void likeToggled(const QJsonObject& song, bool liked);

    // 歌单
    void addToPlaylistRequested(const QJsonObject& song, qint64 playlistId);
    void removeFromPlaylistRequested(const QJsonObject& song, qint64 playlistId);
    void createPlaylistRequested(const QString& name, const QJsonObject& song);

    // 信息
    void showSongInfoRequested(const QJsonObject& song);

private:
    void buildMenu();
    void rebuildPlaylistSubMenu();
    void updateLikeState(bool liked);
    void onAboutToShow();
    void onAboutToHide();

    QJsonObject m_song;
    qint64 m_sourcePlaylistId = 0;
    bool m_liked = false;

    // 依赖(非拥有)
    PlayerController*  m_player = nullptr;
    PlaylistService*  m_playlistService = nullptr;
    LikeService*      m_likeService = nullptr;
    ImageLoader*      m_imageLoader = nullptr;
    ThemeManager*     m_themeManager = nullptr;

    // 子菜单
    QPointer<QMenu> m_playlistSubMenu;

    // 歌单缓存
    QJsonArray m_cachedPlaylists;
    qint64 m_playlistsCacheTime = 0;
    bool m_playlistsFetching = false;
};
```

#### 6.1.2 `LikeService`(新增,薄 Facade)

> 解决当前 `LikesWidget` 直接调用 `NetworkService` 散落收藏逻辑的问题,符合项目硬约束"RedisSearch、MinIO、第三方接口必须通过 Facade 封装"。

```cpp
class LikeService : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(LikeService)

public:
    explicit LikeService(NetworkService* net, QObject* parent = nullptr);

    void loadLikes();                       // 加载收藏列表
    void checkLike(int songId);            // 查询单曲收藏状态
    void toggleLike(int songId, bool liked);

signals:
    void likesLoaded(const QJsonArray& songs);
    void likeChecked(int songId, bool liked);
    void likeChanged(int songId, bool liked);   // 全局同步信号
    void operationFailed(const QString& error);

private:
    void onNetResponse(quint64 reqId, const NetResponse& resp);

    NetworkService* m_net = nullptr;
    QHash<int, bool> m_likeCache;             // UI 层缓存,可被多处复用
    QHash<int, quint64> m_pendingReqs;
};
```

#### 6.1.3 `SongInfoDialog`

```cpp
class SongInfoDialog : public QDialog
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SongInfoDialog)

public:
    explicit SongInfoDialog(const QJsonObject& song, QWidget* parent = nullptr);
    ~SongInfoDialog() override;

private:
    void setupUi(const QJsonObject& song);
};
```

### 6.2 集成到 `PlaylistDetailWidget`

修改 `PlaylistDetailWidget.h` / `.cpp`(不破坏现有接口):

```cpp
// 在 setupUi() 中:
m_list->setContextMenuPolicy(Qt::CustomContextMenu);
connect(m_list, &QListView::customContextMenuRequested,
        this, &PlaylistDetailWidget::onContextMenuRequested);

// 新增私有槽:
void onContextMenuRequested(const QPoint& pos)
{
    QModelIndex index = m_list->indexAt(pos);
    if (!index.isValid()) return;

    // 防抖
    static qint64 lastTs = 0;
    qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (now - lastTs < 200) return;
    lastTs = now;

    QJsonObject song = m_model->trackAt(index.row());
    if (song.isEmpty()) return;

    // ★ 复用菜单实例,避免频繁创建销毁(由 QPointer 持有)
    if (m_contextMenu.isNull()) {
        m_contextMenu = new SongContextMenu(
            m_controller,
            m_playlistService,
            m_likeService,
            m_imageLoader,
            m_themeManager,
            this);
        connectContextMenuSignals();
    }
    m_contextMenu->setSong(song);
    m_contextMenu->setSourcePlaylistId(m_currentPlaylistId);

    QPoint globalPos = m_list->viewport()->mapToGlobal(pos);
    m_contextMenu->exec(adjustMenuPosition(globalPos, m_contextMenu->sizeHint()));
}

// 头文件新增成员:
QPointer<SongContextMenu> m_contextMenu;
LikeService* m_likeService = nullptr;   // 从 ApplicationContext 注入
PlaylistService* m_playlistService = nullptr;
```

### 6.3 智能菜单位置

```cpp
QPoint adjustMenuPosition(const QPoint& cursorPos, const QSize& menuSize) const
{
    QRect screenRect = QGuiApplication::screenAt(cursorPos)
                           ? QGuiApplication::screenAt(cursorPos)->geometry()
                           : QGuiApplication::primaryScreen()->geometry();
    QPoint pos = cursorPos;

    if (pos.x() + menuSize.width() > screenRect.right() - 20) {
        pos.setX(cursorPos.x() - menuSize.width());
    }
    if (pos.y() + menuSize.height() > screenRect.bottom() - 20) {
        pos.setY(cursorPos.y() - menuSize.height());
    }
    pos.setX(qMax(pos.x(), screenRect.left() + 4));
    pos.setY(qMax(pos.y(), screenRect.top()  + 4));
    return pos;
}
```

### 6.4 依赖注入注册

在 `ApplicationContext::initialize()` 中新增(示意):

```cpp
m_likeService = std::make_unique<LikeService>(m_networkService.get());
// 注册到 DI 容器,供 PlaylistDetailWidget / LikesWidget / PlaylistTrackRow 等使用
```

`MainWindow` 创建 `PlaylistDetailWidget` 时,从 `ApplicationContext` 取出 `LikeService`、`PlaylistService` 一并传入。

### 6.5 性能优化

| 优化项 | 方案 |
|--------|------|
| 菜单复用 | `PlaylistDetailWidget` 持有 `QPointer<SongContextMenu>`,不每次 `new` |
| 歌单缓存 | `PlaylistService::loadPlaylists()` 结果在 `SongContextMenu` 内缓存 5 分钟 |
| 懒加载 | 歌单子菜单仅在 `aboutToShow` 时触发请求 |
| 内存管理 | 菜单 `setParent(this)`,父 widget 销毁时自动回收;动画对象用 `QPointer` |
| 事件防抖 | 200ms 内重复右键只响应一次 |
| 局部重绘 | 收藏状态变化仅刷新对应 `PlaylistDelegate` 的索引,不触发整列表 `dataChanged` |

### 6.6 状态管理

收藏状态由 `LikeService` 集中管理(替代原 PRD 中的 `LikeStateManager` 单例):

| 操作 | 流程 |
|------|------|
| 菜单打开 | `SongContextMenu::onAboutToShow` 调 `LikeService::checkLike(songId)`,设置初始图标 |
| 点击收藏 | `LikeService::toggleLike` → 网络成功 → 发 `likeChanged(songId, liked)` |
| 全局同步 | `LikesWidget`、`PlaylistTrackRow` 监听 `likeChanged`,局部刷新对应行 |

---

## 七、数据接口设计

### 7.1 后端 API(已存在或需补齐)

| 接口 | 方法 | 路径 | 请求体 | 响应 |
|------|------|------|--------|------|
| 收藏列表 | GET | `/api/likes` | - | `[{ song }]` |
| 查询收藏状态 | GET | `/api/likes/check?songId={id}` | - | `{ liked: bool }` |
| 切换收藏 | POST | `/api/likes/toggle` | `{ songId, liked }` | `{ success, liked }` |
| 用户歌单列表 | GET | `/api/playlists` | - | `[{ id, name, cover, updatedAt }]` |
| 添加到歌单 | POST | `/api/playlists/{id}/tracks` | `{ songId }` | `{ success }` |
| 从歌单移除 | DELETE | `/api/playlists/{id}/tracks/{songId}` | - | `{ success }` |
| 新建歌单并添加 | POST | `/api/playlists` | `{ name, songId }` | `{ id, name }` |

> 若后端接口已存在则复用,否则需后端同步开发。所有接口由 `LikeService` / `PlaylistService` 封装,UI 不直接调 `NetworkService`。

### 7.2 数据模型

```cpp
// 传输 DTO(与现有 PlaylistModel 一致,使用 QJsonObject)
// song 字段:name / artist / cover / duration / musicId / trackIndex
// playlist 字段:id / name / cover / source / updatedAt
```

### 7.3 错误处理

- 统一使用 `BizException` + 全局异常拦截器(后端)
- 客户端侧:`NetworkService` 已有统一错误回调,`LikeService` / `PlaylistService` 转换为业务信号 `operationFailed(QString)`
- UI 层捕获 `operationFailed` 后通过 Toast 提示"操作失败,请重试"

---

## 八、异常处理与边界

| 场景 | 行为 |
|------|------|
| 屏幕底部边缘右键 | 菜单向上弹出(`adjustMenuPosition`) |
| 屏幕右侧边缘右键 | 菜单向左弹出 |
| 快速连续右键 | 只显示一个菜单(200ms 防抖 + 菜单已显示则忽略) |
| 无网络 | 菜单项照常显示,操作时 Toast "网络连接失败" |
| 空歌单列表 | 子菜单显示"暂无歌单,点击新建" |
| 未登录状态 | "收藏"和"添加到歌单"项禁用(灰色),hover 提示"请先登录" |
| 歌曲数据缺失关键字段 | 相关菜单项禁用(灰色) |
| 添加到歌单失败(已存在) | Toast "歌曲已在歌单中" |
| 歌单缓存过期 | 重新触发 `loadPlaylists`,UI 显示 loading |

---

## 九、测试用例

### 9.1 功能测试

| ID | 测试场景 | 操作 | 预期结果 |
|----|----------|------|----------|
| TC-01 | 显示右键菜单 | 在歌曲行右键 | 菜单在鼠标位置正确显示,样式符合主题 |
| TC-02 | 播放歌曲 | 点击"播放" | 歌曲立即播放,菜单关闭,无 Toast |
| TC-03 | 下一首播放 | 点击"下一首播放" | 歌曲插入到下一首,Toast 提示 |
| TC-04 | 最后播放 | 点击"最后播放" | 歌曲追加到队尾,Toast 提示 |
| TC-05 | 收藏(未收藏) | 点击"收藏" | 收藏成功,菜单项变"取消收藏",全局同步 |
| TC-06 | 取消收藏 | 点击"取消收藏" | 取消成功,菜单项变"收藏",全局同步 |
| TC-07 | 添加到歌单 | 子菜单 → 选择歌单 | 添加成功,Toast 提示 |
| TC-08 | 从歌单移除 | 子菜单 → 点击 ✓ 歌单 | 移除成功,Toast 提示 |
| TC-09 | 新建歌单 | "新建歌单" → 输入名称 → 确认 | 歌单创建成功并添加该歌曲 |
| TC-10 | 查看歌曲信息 | 点击"查看歌曲信息" | 弹出信息对话框,字段完整 |
| TC-11 | 关闭菜单 | 点击菜单外区域 | 菜单关闭 |

### 9.2 边界测试

| ID | 测试场景 | 预期结果 |
|----|----------|----------|
| TC-12 | 屏幕底部边缘右键 | 菜单向上弹出 |
| TC-13 | 屏幕右侧边缘右键 | 菜单向左弹出 |
| TC-14 | 快速连续右键 | 只显示一个菜单 |
| TC-15 | 无网络时操作 | 显示"网络连接失败"提示 |
| TC-16 | 空歌单列表 | 子菜单显示"暂无歌单,点击新建" |
| TC-17 | 未登录状态 | 收藏和歌单操作引导登录 |
| TC-18 | 歌曲数据缺失 | 相关菜单项禁用(灰色) |
| TC-19 | 歌单缓存过期后再次展开 | 重新请求,UI 显示 loading |

### 9.3 性能测试

| ID | 测试场景 | 性能指标 |
|----|----------|----------|
| TC-20 | 首次右键菜单打开 | < 100ms |
| TC-21 | 二次右键菜单打开(复用) | < 30ms |
| TC-22 | 歌单子菜单展开(10 个歌单) | < 150ms |
| TC-23 | 菜单打开时内存占用增量 | < 1MB |
| TC-24 | 反复打开/关闭 100 次 | 无内存泄漏 |

### 9.4 状态同步测试

| ID | 测试场景 | 预期结果 |
|----|----------|----------|
| TC-25 | 在详情页收藏后切换到 Likes 页 | 收藏列表 200ms 内出现该歌曲 |
| TC-26 | 在播放队列面板对同一歌曲取消收藏 | 详情页菜单重新打开时图标为"未收藏" |
| TC-27 | 主题切换 | 菜单颜色立即跟随新主题 |

---

## 十、国际化支持

| 中文 | English |
|------|---------|
| 播放 | Play |
| 下一首播放 | Play Next |
| 最后播放 | Play Last |
| 收藏 | Like |
| 取消收藏 | Unlike |
| 添加到歌单 | Add to Playlist |
| 新建歌单 | New Playlist |
| 查看歌曲信息 | Song Info |
| 暂无歌单 | No Playlist |
| 已添加到 | Added to |
| 已从歌单移除 | Removed from |
| 已收藏 | Liked |
| 已取消收藏 | Unliked |
| 操作失败,请重试 | Operation failed, please retry |
| 网络连接失败 | Network unavailable |
| 歌曲已在歌单中 | Already in playlist |

> 实现方式:所有文案通过 `tr()` 包裹,Qt 翻译文件 `.ts` 由构建脚本统一生成。

---

## 十一、开发任务分解

| 阶段 | 任务 | 依赖 | 交付物 |
|------|------|------|--------|
| **Phase 1** | 基础菜单框架 | - | `SongContextMenu` 类骨架,基础菜单项构建,事件处理 |
| **Phase 2** | 播放控制功能 | Phase 1 | 播放/下一首/最后播放,`PlayerController` 接口扩展(如需) |
| **Phase 3** | `LikeService` 与收藏功能 | Phase 1 | `LikeService` 抽取,收藏状态切换,全局同步 |
| **Phase 4** | 歌单功能 | Phase 1 | 歌单列表加载,添加/移除,新建歌单对话框 |
| **Phase 5** | 歌曲信息对话框 | Phase 1 | `SongInfoDialog` 实现 |
| **Phase 6** | 交互优化 | Phase 1-5 | 智能位置调整、动画、快捷键、Toast |
| **Phase 7** | 联调测试 | Phase 1-6 | 功能测试、边界测试、性能测试、Bug 修复 |
| **Phase 8** | 复用推广(可选) | Phase 7 | `SearchWidget`、`HistoryWidget` 接入 `SongContextMenu` |

### 11.1 依赖关系图

```
Phase 1 ──┬──▶ Phase 2
          ├──▶ Phase 3
          ├──▶ Phase 4
          └──▶ Phase 5
                 │
                 ▼
              Phase 6 ──▶ Phase 7 ──▶ Phase 8(可选)
```

---

## 十二、验收标准

- [ ] 所有菜单项功能正常运行(TC-01 ~ TC-11)
- [ ] 菜单样式符合设计规范,与 `PlaylistTrackRow` 菜单视觉一致
- [ ] 菜单位置智能适配屏幕边缘(TC-12 ~ TC-13)
- [ ] 收藏状态实时同步,多页面一致(TC-25 ~ TC-26)
- [ ] 菜单打开/关闭流畅无卡顿(性能指标达标)
- [ ] 反复打开/关闭 100 次无内存泄漏(TC-24)
- [ ] 所有 Toast 提示文案准确
- [ ] 快捷键正常工作(Enter / Ctrl+→ / Ctrl+↓)
- [ ] 中英文切换支持
- [ ] 主题切换时菜单颜色立即跟随(TC-27)
- [ ] 代码 Review 通过(符合 QPointer / 依赖注入 / 单一职责等约束)
- [ ] `LikeService` 抽取完成,`LikesWidget` 同步重构为通过 `LikeService` 取数
- [ ] `ApplicationContext` 正确注册 `LikeService`,无单例残留

---

## 十三、风险与依赖

| 风险 / 依赖 | 影响 | 缓解措施 |
|-------------|------|----------|
| 后端收藏/歌单接口未补齐 | Phase 3/4 阻塞 | 提前与后端对齐 API 契约,Mock 数据先行 |
| `PlayerController` 缺少 `playNext(单个歌曲)` 接口 | Phase 2 阻塞 | 在 `PlaylistQueue` 增加插入接口,`PlayerController` 暴露薄封装 |
| 现有 `LikesWidget` 直调 `NetworkService` | Phase 3 需重构 | 顺带补齐 `LikeService`,逐步迁移 |
| Qt 端无统一 Toast 组件 | 反馈体验差 | Phase 6 同步补齐 `Toast` 组件(参考 Vue 端 `Toast.vue`) |
| 主题切换时 QSS 不自动刷新 | 视觉不一致 | 由 `ThemeManager` 统一注入 `QMenu` 样式,不硬编码 |
| 多页面共享菜单实例时的状态污染 | 收藏图标错乱 | `setSong` 时强制重新查询 `LikeService::checkLike` |

---

## 十四、附录

### 14.1 相关文件清单

| 文件 | 用途 |
|------|------|
| [PlaylistDetailWidget.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/PlaylistDetailWidget.h) | 集成入口(需修改) |
| [PlaylistMenu.cpp](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/playbar/PlaylistMenu.cpp) | 视觉/代码基线参考 |
| [ApplicationContext.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/application/ApplicationContext.h) | 依赖注入容器(需注册 `LikeService`) |
| [PlayerController.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/application/PlayerController.h) | 播放控制接口(可能需扩展) |
| [PlaylistService.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/service/playlist/PlaylistService.h) | 歌单 Service(需扩展 add/remove) |
| [LikesWidget.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/LikesWidget.h) | 收藏页面(顺带重构) |

### 14.2 新增文件

| 文件 | 内容 |
|------|------|
| `src/ui/widgets/SongContextMenu.h/.cpp` | 右键菜单组件 |
| `src/ui/widgets/SongInfoDialog.h/.cpp` | 歌曲信息对话框 |
| `src/service/like/LikeService.h/.cpp` | 收藏 Facade |

### 14.3 变更记录

| 版本 | 日期 | 变更 | 作者 |
|------|------|------|------|
| v1.0 | 2026-07-16 | 初稿,基于原 PRD 重写,集成至当前 `ApplicationContext` / `PlaylistDetailWidget` 架构 | - |
