# SonicCoveradio Qt Client 工业级开发规范

> **Version：V2.0**
>
> **项目路径：** `G:\GitLocal\lzjGlobalVideo\client-qt-desktop`
>
> 本文档适用于 SonicCoveradio Qt Desktop Client。
> 本规范高于普通开发需求。
>
> AI 在分析、设计、编写、修改任何 Qt 代码之前，必须完整遵守本文档，不允许为了快速实现功能而破坏整体架构。

---

## 一、项目定位

本项目不是 Demo，也不是学习项目。

**定位：** 工业级跨平台音乐播放器客户端

**对标目标：**
- Apple Music Desktop
- Spotify Desktop
- 网易云音乐 PC
- QQ Music PC

**技术路线：**
- ✅ Qt Widgets（坚持）
- ❌ 不是 Qt Quick
- ❌ 不是 QML

**项目要求：**
- 长期维护（3年以上）
- 持续扩展
- 多人协作
- 低内存
- 现代 UI

---

## 二、最高开发原则（Highest Priority）

AI 必须始终遵守以下原则（优先级从高到低）：

### 第一原则：架构优先

任何代码修改都不得破坏既有架构。

如果某种实现方式虽然能完成需求，但会降低模块化、增加耦合或影响后续维护，则禁止采用。

### 第二原则：组件优先

所有 UI 必须优先复用已有组件。

如果一个组件未来会出现两次及以上，必须抽象为公共组件。

严禁在多个页面复制相同 UI 代码。

### 第三原则：职责单一（Single Responsibility Principle）

每个类只负责一件事情。

| 类 | 职责 |
|---|---|
| `HomePage` | 页面布局 |
| `MusicCard` | 歌曲卡片展示 |
| `SearchBar` | 搜索输入 |
| `PlayerController` | 播放控制 |
| `ThemeManager` | 主题管理 |

严禁一个类同时承担 UI、业务、网络等多种职责。

### 第四原则：统一设计语言

整个客户端必须保持一致：

- 颜色
- 字体
- 圆角
- 间距
- 阴影
- 动效
- 图标
- 交互方式

禁止某个页面使用独立设计风格。

### 第五原则：最小改动原则（Minimal Change Principle）

任何修改都必须遵循"最小改动原则"：在满足需求的前提下，优先复用现有架构和组件，禁止因局部功能开发而大规模重构、随意移动文件、修改公共接口或引入新的设计模式。

对于任何涉及架构调整的改动，必须先分析现有实现、说明改动理由、评估影响范围，并提供兼容方案后再实施。

---

## 三、工程架构规范

Qt 工程必须采用分层架构：

```
src/
├── core/           # 核心层（不依赖 UI）
│   ├── network/    # HTTP 客户端、网络请求
│   ├── audio/      # 音频引擎
│   ├── lyric/      # 歌词解析
│   ├── cache/      # 本地缓存
│   ├── database/   # SQLite 操作
│   ├── theme/      # 主题管理器
│   └── thread/     # 线程池
│
├── service/        # 服务层（业务编排）
│   ├── player/     # 播放服务
│   ├── playlist/   # 歌单服务
│   ├── search/     # 搜索服务
│   ├── login/      # 登录服务
│   └── history/    # 历史服务
│
├── ui/             # 界面层（纯展示）
│   ├── pages/      # 各页面
│   ├── widgets/    # 公共 UI 组件
│   ├── dialogs/    # 弹窗
│   ├── playbar/    # 播放栏
│   ├── overlay/    # 悬浮层
│   └── navigation/ # 导航组件
│
├── resources/      # 资源文件
│   ├── icons/
│   ├── images/
│   ├── qss/
│   └── fonts/
│
└── utils/          # 工具类
```

**分层原则：**
- Core 不依赖 UI
- Service 不直接操作 Widget
- UI 不处理业务逻辑
- 禁止跨层直接访问

---

## 四、页面职责规范

Page（页面）只负责：
- 页面布局
- 页面切换
- 页面状态同步

**禁止页面承担以下职责：**
- ❌ 网络请求
- ❌ SQL 操作
- ❌ JSON 解析
- ❌ 播放控制
- ❌ 文件 IO

所有业务逻辑必须由 Service 层完成。

---

## 五、Widget 组件规范

Widget 必须高度模块化。

### 已有公共组件列表

| 组件 | 用途 |
|---|---|
| `SCButton` | 通用按钮（primary/ghost/icon/danger） |
| `SCCard` | 玻璃拟态卡片容器 |
| `SCSearchBar` | 搜索输入框 |
| `SCNavigationItem` | 导航项 |
| `SCMusicCard` | 歌曲卡片 |
| `SCAlbumCover` | 圆角封面图 |
| `SCGlassWidget` | 磨砂玻璃容器基类 |
| `SCPlayerControls` | 播放控制按钮组 |
| `SCProgressBar` | 进度条 |
| `SCTag` | 标签徽章 |
| `SCSectionTitle` | 区块标题 |
| `SCVinylWidget` | 黑胶唱片动画 |

### 要求

- 每个 Widget 独立维护
- 禁止多个页面复制相同代码
- 禁止 God Widget

---

## 六、QSS 管理规范

所有 UI 样式统一由 ThemeManager 管理。

### 全局禁止

| 禁止项 | 说明 |
|---|---|
| ❌ `setStyleSheet(...)` | 禁止在 C++ 中设置内联样式 |
| ❌ `QColor(...)` 硬编码 | 颜色全部来自 ThemeManager |
| ❌ `background:#E67F58` | 禁止在 C++ 中写颜色值 |

### 正确做法

颜色、字体、圆角、阴影全部由以下文件统一管理：

- `res/theme/theme-light.qss` — 浅色主题
- `res/theme/theme-dark.qss` — 深色主题

Widget 只允许设置：
- `objectName` — 选择器定位
- `property` — 状态控制（如 `current="true"`）
- `state` — 属性状态

**禁止 Widget 控制样式。**

---

## 七、UI 视觉规范

### 设计风格：Modern Music Player

**关键词：**
- Minimal（极简）
- Glassmorphism（玻璃拟态）
- Soft Shadow（柔和阴影）
- Rounded（圆角）
- Layered（分层）
- Card Design（卡片设计）
- Low Saturation（低饱和度）
- Comfortable White Space（舒适留白）

**参考：**
- Apple Music
- Spotify
- 网易云音乐
- Mineradio

**禁止风格：**
- ❌ Qt 默认风格
- ❌ Windows 默认控件风格
- ❌ Designer 风格

---

## 八、页面布局规范

整个客户端采用统一布局：

```
MainWindow
├── NavigationBar   # 顶部导航
├── ContentArea     # 内容区域
│   ├── HomePage        # 首页
│   ├── PlaylistPage    # 歌单页
│   ├── SearchPage      # 搜索页
│   ├── HistoryPage     # 历史页
│   └── SettingsPage    # 设置页
└── PlayerBar       # 底部播放栏
```

### 首页内容结构

```
Hero Banner
    ↓
Search
    ↓
Quick Access（快捷入口）
    ↓
Recommend Playlist（推荐歌单）
    ↓
Recently Played（最近播放）
    ↓
Discover Music（发现音乐）
```

保持统一留白，禁止页间风格跳跃。

---

## 九、主题规范

### 必须支持

- **Light Theme（浅色主题）**
- **Dark Theme（深色主题）**

### 要求

- 无需重启即可切换
- 所有颜色必须来自 ThemeManager
- 禁止颜色写死

### 切换流程

1. `ThemeManager::toggle()` 或 `setTheme("dark"/"light")`
2. 加载对应 QSS 文件
3. 刷新所有顶层 Widget（`unpolish` + `polish`）
4. 发射 `themeChanged` 信号供自定义绘制组件重绘

---

## 十、性能规范

### 内存目标

| 运行场景 | 内存上限 |
|---|---|
| 前台正常运行 | ≤ 130 MB |
| 后台播放（托盘） | ≤ 70 MB |

### 性能原则

| 原则 | 说明 |
|---|---|
| 页面按需加载 | 避免启动加载所有页面 |
| 图片 LRU 缓存 | 限制封面缓存数量 |
| 网络异步 | 所有网络请求非阻塞 |
| 数据库异步 | SQLite 操作放入子线程 |
| 播放线程独立 | 音频解码和 UI 分离 |

### 禁止行为

- ❌ UI 阻塞（主线程 > 16ms）
- ❌ 耗时操作在主线程执行

---

## 十一、AI 修改代码规范

AI 不允许直接修改代码。每次开发必须按以下流程：

### Step 1 — 分析需求

明确要做什么。

### Step 2 — 分析当前架构

说明为什么需要修改。

### Step 3 — 说明影响

列出涉及的文件和模块，例如：

> 涉及：MainWindow / ThemeManager / HomePage / PlayerBar

### Step 4 — 设计方案

说明：
- 为什么这样设计
- 为什么符合工业级标准

### Step 5 — 等待确认

未经确认不得修改。

### Step 6 — 开始修改

每一步必须说明修改目的。

### Step 7 — 修改完成报告

输出：
- 影响文件列表
- 新增类
- 修改类
- 依赖关系
- 测试方法

---

## 十二、禁止事项（Hard Rules）

AI 严禁以下行为：

| 禁止项 | 说明 |
|---|---|
| ❌ 擅自修改目录结构 | 必须遵循现有架构 |
| ❌ 擅自引入第三方库 | 需提前评估 |
| ❌ 为实现功能而删除已有代码 | 尊重既有实现 |
| ❌ 修改无关模块 | 遵循最小改动原则 |
| ❌ 一个 cpp 超过 800 行 | 拆分职责 |
| ❌ 一个 Widget 承担多个职责 | 单一职责 |
| ❌ 页面直接访问数据库 | 通过 Service 层 |
| ❌ 页面直接请求网络 | 通过 Service 层 |
| ❌ 在 UI 中写业务逻辑 | UI 只做展示 |
| ❌ 在 C++ 中硬编码颜色/字体/尺寸 | 由 QSS 管理 |
| ❌ 到处调用 `setStyleSheet()` | 使用 ThemeManager |
| ❌ 使用魔法数字 | 使用命名常量 |
| ❌ 复制粘贴相同代码 | 抽取公共组件 |
| ❌ 为追求视觉效果牺牲性能 | 性能优先 |
| ❌ 未分析架构直接改代码 | 先设计再编码 |

---

## 十三、最终目标

Qt 客户端最终应达到以下标准：

1. **工业级项目结构** — 模块边界清晰
2. **完全解耦** — 页面、组件、业务、核心能力分离
3. **UI 风格统一** — 浅色/深色主题无缝切换
4. **组件可复用** — 新增页面无需重复开发
5. **性能满足长期运行** — 后台播放需求
6. **可扩展** — 后续功能无需推翻现有架构
7. **可维护、可测试** — 适合作为长期演进的产品级客户端
