# SonicCoveradio Qt 客户端全链路审计报告

| 项 | 内容 |
|----|------|
| 文档版本 | v1.0 |
| 审查日期 | 2026-07-16 |
| 审查范围 | `client-qt-desktop/src/` 全码 + 16 份 docs 原则基线 |
| 使用 Skill | qt-cpp-review · qt-ui-design · gpt-taste |
| 审查方法 | 4 个并行子代理（C++ 代码审查 / UI 规范审查 / 视觉交互审查 / 架构合规审查） |
| 综合评分 | **6.5 / 10** |

---

## 一、审查概览

| 维度 | 评分 | 关键发现 |
|------|------|----------|
| C++ 代码质量 | 6/10 | 1 个 use-after-free、1 个线程泄漏、1 个跨线程 DB、SSL/超时缺失 |
| UI 规范合规 | 5/10 | 品牌色与文档冲突、毛玻璃未真正实现、设计令牌缺失 |
| 视觉与交互 | 5/10 | Hero 拥挤、AIDA 缺 Desire/Action 层、动画微交互严重缺失 |
| 架构合规 | 6.5/10 | 测试覆盖 <10%、Service 越层访问 DB、双网络栈冗余 |
| 音乐纯粹性 | 7/10 | 黑胶无呼吸、其他行无模糊、topBar 不参与自动隐藏 |

**问题汇总**: P0 立即修复 12 项 / P1 近期修复 14 项 / P2 中期优化 16 项 / 总计 42 项

---

## 二、P0 严重问题（必须立即修复）

### P0-1 ★ use-after-free / double-free（运行时崩溃风险）

- **文件**: [ImmersivePlayerWidget.cpp:843-858](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/ImmersivePlayerWidget.cpp#L843-L858)
- **置信度**: 95/100
- **问题**: `m_buttonShadows` 缓存了 `QGraphicsDropShadowEffect*`，鼠标离开接近范围时 `btn->setGraphicsEffect(nullptr)` 会让 Qt **立即删除** effect，但 `m_buttonShadows` 仍持有悬空指针。下次鼠标再次接近触发 `shadow->setBlurRadius(...)` 导致 use-after-free；析构 `delete shadow` 导致 double-free。
- **修复**: else 分支中先 `m_buttonShadows.remove(btn)` 再 `setGraphicsEffect(nullptr)`；或改用 `QPointer<QGraphicsDropShadowEffect>` 管理。

### P0-2 ★ 网络请求无超时、无重试、无错误回退 UI

- **文件**: [HomeWidget.cpp:312-328](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/HomeWidget.cpp#L312-L328)
- **问题**: `loadData()` 发起 3 个 NetRequest 未设置 `timeoutMs`。401/500/超时全部静默跳过 `refreshXXX`，所有卡片停留 skeleton。`checkLoadingDone` 仍 `emit dataReady()`，用户看到的是"全骨架首页"。
- **修复**: ① 设置 `timeoutMs = 10000`；② 非 200 显示 SCToastWidget 错误；③ skeleton 超 8s 切换"加载失败，点击重试"卡片。

### P0-3 ★ NetworkWorker 缺失 SSL/超时/error 检查

- **文件**: [NetworkWorker.cpp:197,263,380](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/core/thread/NetworkWorker.cpp)
- **置信度**: 90/100
- **问题**: ① 未连接 `sslErrors`；② 未 `setTransferTimeout`；③ `readAll()` 前未检查 `reply->error()`，无法区分网络错误与 HTTP 错误。对比 `NetworkService.cpp` 已正确处理这三项。
- **修复**: 仿照 `NetworkService.cpp:45-50,366` 补齐 SSL/超时/error 检查。

### P0-4 ★ QSqlDatabase 跨线程使用（UB，可能损坏本地音乐数据库）

- **文件**: [LocalMusicScanner.cpp:109,150](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/service/local/LocalMusicScanner.cpp#L109)
- **置信度**: 85/100
- **问题**: `doScan()` 在 `QThread::create` 后台线程使用 `QSqlDatabase::database("local_cache")`，若该连接在主线程创建，属于未定义行为。
- **修复**: 后台线程通过唯一连接名创建独立连接（`addDatabase("QSQLITE", "local_cache_scan_" + threadId)`），扫描结束移除。

### P0-5 ★ HttpClient m_worker 内存泄漏

- **文件**: [HttpClient.cpp:49-62](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/core/network/HttpClient.cpp#L49-L62)
- **置信度**: 85/100
- **问题**: `shutdown()` 先 `m_networkThread->quit() + wait(5000)` 使线程事件循环退出，**之后**才 `m_worker->deleteLater()`。线程已退出，DeferredDelete 事件永不会被处理 → worker 泄漏。
- **修复**: 在 `quit()` 前调用 `m_worker->deleteLater()`；或线程停止后直接 `delete m_worker`。

### P0-6 ★ 测试覆盖严重不足（核心域零测试）

- **现状**: tests/ 仅 3 个文件（tst_playlistmodel / tst_playlistqueue / tst_songcontextmenu），覆盖率估计 <10%
- **文档要求**: `12_testing.md` Domain/Core >70%，`00_vision.md` 核心模块 >80%
- **缺失测试的核心组件**: PlayerController、PlaybackStateMachine、ImageLoader、NetworkService、LyricParser、PlaybackRepository
- **修复**: 优先补齐上述 6 个核心组件单元测试，建立 CI `ctest` 门禁。

### P0-7 ★ Service 层越层访问数据库（绕过 Repository）

- **文件**:
  - [PlaybackStatsService.h:35](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/service/analytics/PlaybackStatsService.h#L35) 直接持有 `QSqlDatabase m_db`
  - [LocalCache.h:61](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/service/offline/LocalCache.h#L61) 直接持有 `QSqlDatabase m_db`
  - [DownloadManager.h:65](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/service/download/DownloadManager.h#L65) 直接持有 `QSqlDatabase m_db`
  - [LocalMusicScanner.cpp:109,150,184,210,218](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/service/local/LocalMusicScanner.cpp#L109)
- **违反**: 原则一（架构优先）+ 分层约束
- **修复**: 抽取 `PlaybackStatsRepository` / `DownloadRepository` 等，将 `QSqlDatabase` 下沉到 Repository 层。

### P0-8 ★ Hero 区域搜索框 380px 在窄窗口挤压品牌文字

- **文件**: [HomeWidget.cpp:118](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/HomeWidget.cpp#L118)
- **问题**: 900px 最小窗口下，减去 margins 80 + 黑胶 180 + spacing 40 = 600px，搜索框 380px 占用，文字列仅剩 220px，heroBrand "SonicCoveradio" 36px 字号需 ~280px，被截断。
- **修复**: 搜索框 minWidth 降为 280px；黑胶在 < 1000px 窗口隐藏或缩到 120×120。

### P0-9 ★ SCSongCard (Song 模式) 无 hover/pressed 视觉反馈

- **文件**: [SCSongCard.cpp:30](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/widgets/cards/SCSongCard.cpp#L30)
- **问题**: Song 模式使用 `Variant::Default`，不匹配 QSS glass 选择器，无 hover 反馈，违反 Affordance + Doherty Threshold。
- **修复**: 改为 `Variant::Glass`，或 enterEvent 中 `setProperty("hover", true) + polish`，与 SCPlaylistCard 一致。

### P0-10 ★ 黑胶无呼吸效果（违反 docs/04 规范 + 项目硬约束）

- **文件**: [ImmersivePlayerWidget.cpp:426-495](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/ImmersivePlayerWidget.cpp#L426-L495)
- **问题**: docs/04 line 197 要求"呼吸效果（缩放 1.000→1.010 循环，6秒）"。`updateVinylFrame` 仅做旋转和唱臂插值，**完全没有 scale 呼吸**。
- **修复**: 在 `drawVinylDisc` 前 `p.scale(breathScale, breathScale)`，`breathScale = 1.0 + 0.01 * (1 + cos(phase)) / 2`，phase 每帧 += `2π/(6000/33)` ≈ 0.0345。

### P0-11 ★ SCVinylWidget 呼吸周期实际约 24 秒（远超规范 6 秒）

- **文件**: [SCVinylWidget.h:50](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/widgets/SCVinylWidget.h#L50)
- **问题**: `m_breathSpeed = 0.0087`，33ms timer，完整周期 = 2π/0.0087 × 33ms ≈ 23.8s。规范要求 6s（应为 0.0345）。
- **修复**: `m_breathSpeed = 0.0345`（6 秒周期）。

### P0-12 ★ Greeting 使用 UTC 时间判断时段（中国用户文案错乱）

- **文件**: [HomeWidget.cpp:696](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/HomeWidget.cpp#L696)
- **问题**: `QDateTime::currentDateTimeUtc()` 取 UTC 时间，中国时区 UTC+8 会偏移 8 小时。凌晨 4 点 UTC 实际是中午 12 点 CST，greeting 文案错乱。
- **修复**: 改为 `QDateTime::currentDateTime()`（本地时间）。

---

## 三、P1 重要问题（近期修复）

### P1-1 ImmersivePlayerWidget m_controlsAnim 未使用 QPointer

- **文件**: [ImmersivePlayerWidget.h:163](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/ImmersivePlayerWidget.h#L163)
- **违反**: 项目硬约束"所有 Qt 动画成员变量必须使用 QPointer"
- **修复**: 改为 `QPointer<QPropertyAnimation> m_controlsAnim;`。同时该动画是死代码（从未 start），可直接删除。

### P1-2 双网络栈冗余

- **文件**: [HttpClient.cpp:14-15](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/core/network/HttpClient.cpp) + [NetworkService.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/core/network/NetworkService.h)
- **问题**: HttpClient（WorkerThread+NetworkWorker 旧栈）与 NetworkService（新栈）并存，违反单一职责。
- **修复**: 废弃 HttpClient+NetworkWorker，统一到 NetworkService。

### P1-3 Service 绕过 NetworkService 直接 new QNetworkAccessManager

- **文件**: [DownloadTask.cpp:27](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/service/download/DownloadTask.cpp#L27) + [AutoUpdater.cpp:21](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/service/updater/AutoUpdater.cpp#L21)
- **违反**: 原则七 Facade 封装
- **修复**: 通过 NetworkService::send() 发送请求。

### P1-4 UI 层直接访问 NetworkService（绕过 Service 层）

- **文件**: HomeWidget / HistoryWidget / LocalMusicWidget / SettingsWidget / ImmersivePlayerWidget / MainWindow.cpp:521-540
- **违反**: 分层约束
- **修复**: 创建 HomeService / HistoryService 等封装网络请求。

### P1-5 God Object 拆分

| 类 | 行数 | 问题 | 建议 |
|----|------|------|------|
| MainWindow.cpp | 817 | Win32 native 事件 190 行 | 抽离 WindowFrameHelper |
| SettingsWidget.cpp | 816 | 7 个 Tab 全部内嵌 | 拆为 GeneralSettingsTab / AppearanceSettingsTab 等 |
| ImmersivePlayerWidget.cpp | 784 | UI + 黑胶绘制 + 歌词 + 控制栏 + 动画 | 绘制逻辑下沉（已部分下沉到 ImmersiveBgLayer） |
| HomeWidget.cpp | 652 | UI + 网络 + 合并 + 卡片池 + 懒加载 + 性能监控 | 网络请求抽出 HomeService |

### P1-6 36 个 QGraphicsOpacityEffect 同时存在（首页卡顿主因）

- **文件**: [SCSongCard.cpp:61-63](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/widgets/cards/SCSongCard.cpp#L61-L63)
- **问题**: 每张 SCSongCard 永久持有 `QGraphicsOpacityEffect`，HomeWidget 卡片池预创建 36 张卡片 → 36 个 effect 同时存在，每个 effect 强制 widget 渲染到 pixmap buffer，GPU 内存与合成开销显著。
- **修复**: 动画结束后立即 `setGraphicsEffect(nullptr)` 移除 effect；或改用 QPainter 在 paintEvent 中绘制半透明。

### P1-7 内容区 setMaximumWidth(1200) 与"动态响应式"冲突

- **文件**: [HomeWidget.cpp:60](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/HomeWidget.cpp#L60)
- **问题**: 2K/4K 大屏两侧数百像素空白，浪费屏幕。
- **修复**: 移除 maxWidth，改用 `QSizePolicy::Expanding`；或在 > 1600px 断点切双栏。

### P1-8 三个 song section 在大屏下垂直堆叠，横向空间浪费

- **文件**: [HomeWidget.cpp:222-253](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/HomeWidget.cpp#L222-L253)
- **修复**: 宽度 > 1000px 时改用 2 列 QGridLayout。

### P1-9 空状态对比度低于 WCAG AA 4.5:1

- **文件**: theme-dark.qss:1497-1503, 1463, 1493, 1407
- **问题**: `rgba(245,242,250,0.4)` 等效对比度 ~3.8:1
- **修复**: alpha 提升到 0.62+ 达到 4.5:1。

### P1-10 排行榜卡片点击索引语义混乱

- **文件**: [HomeWidget.cpp:277-284](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/HomeWidget.cpp#L277-L284)
- **问题**: `card->song()["id"]` 中 `song()` 返回的却是榜单对象，语义混乱。同时 `playlistClicked(int)` 信号在 MainWindow 连接到 `showPlaylistDetail(qint64)`，类型从 int 隐式提升到 qint64，64 位平台上 ID > 2^31 时溢出。
- **修复**: SCSongCard 增加 `rankingId()` 访问器；signal 参数统一为 `qint64`。

### P1-11 顶部 backBtn 不参与自动隐藏（视觉割裂）

- **文件**: [ImmersivePlayerWidget.cpp:285-297](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/ImmersivePlayerWidget.cpp#L285-L297)
- **问题**: 仅底部 controlsArea 隐藏，顶部 topBar 始终可见，破坏沉浸感。
- **修复**: topBar 纳入 m_controlsArea，或 setControlsVisible 同时操作 topBar。

### P1-12 歌词其他行无"轻微模糊"

- **文件**: [LyricCanvas.cpp:286-297](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/playbar/LyricCanvas.cpp#L286-L297)
- **违反**: docs/04 line 201
- **修复**: 对 dist > 5 的行使用 `QGraphicsBlurEffect`（radius 1-2px）。

### P1-13 SCPlaylistCard hover 动画 "pos" 属性触发 layout recalc

- **文件**: [SCPlaylistCard.cpp:309-314](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/ui/widgets/cards/SCPlaylistCard.cpp#L309-L314)
- **问题**: 动画 geometry 触发父 QGridLayout 重新计算，违反"仅动画 transform/opacity"原则。
- **修复**: 改用 QGraphicsEffect 或自定义 paintEvent 绘制 hover 抬升。

### P1-14 品牌色与 docs/04 令牌冲突

- **现状**: docs/04 Primary `#6366f1`（靛蓝）vs 实际 `#ff6b35`（橙）+ `#a855f7`（紫）
- **修复**: 同步更新 docs/04 设计令牌表为实际品牌色。

---

## 四、P2 中期优化

### 架构与代码质量

| ID | 问题 | 文件 |
|----|------|------|
| P2-1 | 文件命名矛盾（docs snake_case vs 实际 PascalCase） | docs/05 + 全项目 |
| P2-2 | DTO/VO 隔离弱（QJsonObject 普遍透传） | Widget 层 |
| P2-3 | 错误处理不统一（NetworkService 信号 vs PlaybackRepository Result<T>） | 全局 |
| P2-4 | QPair 建议改 std::pair | PlaybackStateMachine.h |
| P2-5 | QAtomicInt 建议改 std::atomic | LocalMusicScanner.h |
| P2-6 | LyricCache get 前缀 getter 违反 Qt 命名 | LyricCache.h |
| P2-7 | QList<QString> 应使用 QStringList | LyricCache.h |
| P2-8 | PlaylistModel data() switch 包含 default 抑制 -Wswitch | PlaylistModel.cpp |
| P2-9 | PlaylistModel 枚举缺少显式底层类型 | PlaylistModel.h |
| P2-10 | roleNames() 每次重建 QHash | PlaylistModel.cpp |

### UI/UX 与视觉

| ID | 问题 | 文件 |
|----|------|------|
| P2-11 | SCGlassWidget 毛玻璃仅 WA_StyledBackground，无 backdrop-filter 等价物 | SCGlassWidget.h |
| P2-12 | ImmersivePlayerWidget m_bgLayer QGraphicsBlurEffect 模糊纯色渐变无效 | ImmersivePlayerWidget.cpp:74-77 |
| P2-13 | QSS 大量硬编码颜色，未通过令牌系统管理 | theme-dark.qss |
| P2-14 | QSS 字号超出 docs/04 令牌范围（heroBrand 36px > max 24px） | theme-dark.qss:668 |
| P2-15 | 全项目无 prefers-reduced-motion 支持 | 全局 |
| P2-16 | LyricOverlay/LyricCanvas 硬编码 "Microsoft YaHei" 字体 | LyricOverlay.cpp:84 |

---

## 五、HomeWidget 专项审查（用户重点报告）

### 5.1 UI 小问题清单

| ID | 问题 | 文件:行 | 严重度 |
|----|------|---------|--------|
| UI-1 | Hero spacing=40 非设计令牌值（应为 32 或 48） | HomeWidget.cpp:93 | P1 |
| UI-2 | 搜索框 minWidth=380 在窄窗口挤压品牌文字 | HomeWidget.cpp:118 | P0 |
| UI-3 | 黑胶 setFixedSize(180,180) 无法响应窗口尺寸 | HomeWidget.cpp:127 | P0 |
| UI-4 | heroBrand QSS font-size:36px 超出令牌范围 | theme-dark.qss:668 | P2 |
| UI-5 | m_content->setMaximumWidth(1200) 大屏两侧大量空白 | HomeWidget.cpp:60 | P1 |
| UI-6 | 双栏 setMinimumWidth(300/360) 窄窗口无断点切换单栏 | HomeWidget.cpp:167,194 | P1 |
| UI-7 | 三个 song section 垂直堆叠，大屏横向空间浪费 | HomeWidget.cpp:235 | P1 |
| UI-8 | quickGrid spacing=14 非令牌值 | HomeWidget.cpp:137 | P2 |
| UI-9 | emptyHint 文字对比度 ~3.8:1 低于 WCAG AA | theme-dark.qss:1499 | P1 |
| UI-10 | SCSongCard (Song 模式) 无 hover 视觉反馈 | SCSongCard.cpp:30 | P0 |
| UI-11 | 副标题"沉浸式音乐体验 · 你的私人流媒体电台"与品牌名语义重复 | HomeWidget.cpp:110 | P2 |
| UI-12 | 推荐歌单 grid 空状态无 col-span 占满 | HomeWidget.cpp:424 | P2 |

### 5.2 性能问题清单

| ID | 问题 | 文件:行 | 严重度 |
|----|------|---------|--------|
| P-1 | 36 个 QGraphicsOpacityEffect 同时存在（首页卡顿主因） | SCSongCard.cpp:61-63 | P1 |
| P-2 | loadVisibleImages 缺少 resize 触发点 | HomeWidget.cpp:84-85 | P2 |
| P-3 | paintEvent 每帧调用 m_perf->startFrame/endFrame | HomeWidget.cpp:593-598 | P2 |
| P-4 | event() 每个 event 调用 countLayoutPolish（高频事件开销） | HomeWidget.cpp:600-604 | P2 |
| P-5 | showEmptyHint() 死代码 + 潜在 QLabel 泄漏 | HomeWidget.cpp:715-742 | P2 |
| P-6 | 网络请求无超时/重试/错误回退 UI | HomeWidget.cpp:312-328 | P0 |
| P-7 | loadData 防重入检测不全，异常断开永久卡死 | HomeWidget.cpp:314-317 | P1 |
| P-8 | 黑胶 30fps 软件渲染，首页+沉浸式双计时器 | ImmersivePlayerWidget.cpp:25 + SCVinylWidget.cpp:14 | P2 |
| P-9 | UIPerfMonitor qDebug() 输出 I/O 开销 | UIPerfMonitor.h | P2 |
| P-10 | m_perf 死代码路径（startCtorTimer/logFirstShow 从未调用） | HomeWidget.cpp:41 | P2 |

### 5.3 交互逻辑缺陷清单

| ID | 问题 | 文件:行 | 严重度 |
|----|------|---------|--------|
| I-1 | ranking 卡片点击 song()["id"] 语义混乱（song() 返回榜单对象） | HomeWidget.cpp:280 | P1 |
| I-2 | eventFilter 用 MouseButtonRelease 触发播放（无单击/双击区分） | HomeWidget.cpp:258 | P2 |
| I-3 | SCSongCard 无 hover/pressed 视觉反馈 | SCSongCard.cpp | P0 |
| I-4 | 双击不触发不同行为 | HomeWidget.cpp:256-310 | P2 |
| I-5 | 搜索框 navigateTo(2) 硬编码页面索引 | HomeWidget.cpp:120 | P2 |
| I-6 | showEvent 触发 loadData 缺乏 loginStateChanged 显式门控 | HomeWidget.cpp:578-591 | P2 |
| I-7 | refresh() 在网络断开时一直 loading 状态 | HomeWidget.cpp:707-713 | P0 |
| I-8 | greeting 使用 UTC 时间判断时段（中国用户文案错乱） | HomeWidget.cpp:696 | P0 |
| I-9 | eventFilter 与 SCPlaylistCard::mousePressEvent 双路径并存 | HomeWidget.cpp:256 + SCPlaylistCard.cpp:350 | P2 |

---

## 六、AIDA 结构对齐分析（gpt-taste）

| 层 | 状态 | 评述 |
|----|------|------|
| Attention (Hero) | 部分 | 有 Hero 但缺冲击力，文字+搜索框+黑胶拥挤 |
| Interest (Features) | 有 | QuickCards + 双栏 + 三栏歌曲列表 |
| Desire (滚动/Media) | **缺失** | 无 sticky title、无 parallax、无 scale & fade、无 scrubbing text reveal |
| Action (CTA) | **缺失** | 无"开始你的音乐之旅"按钮、无 footer、无强引导动作 |

---

## 七、视觉冲击力评分

| 模块 | 评分 | 评述 |
|------|------|------|
| 首页 (HomeWidget) | 5/10 | 信息密度足但布局拥挤、Hero 缺冲击力、无滚动惊喜 |
| 沉浸式播放器 | 7/10 | 黑胶 + 动态背景渐变有质感，但进入过渡缺失 cinematic 感 |
| 播放栏 (PlayerBar) | 6/10 | 控件齐全但 hover 无呼吸、当前歌曲信息不够突出 |
| 黑胶组件 | 5/10 | 渐变实现到位，但 30fps 软件渲染、呼吸 1.010 几乎不可见 |
| 卡片组件 | 5/10 | 三种卡片边距/视觉不统一、仅 PlaylistCard 有 hover 动画 |

---

## 八、跨端一致性审查

| 令牌维度 | docs/04 规范 | 实际实现 | 一致性 |
|----------|--------------|---------|--------|
| Primary 颜色 | `#6366f1` (indigo) | `#ff6b35` (橙) + `#a855f7` (紫) | ✗ 严重不一致 |
| FontSizeXS~XXL | 10~24px | 多数一致，heroBrand 36px 超范围 | △ 部分 |
| SpacingXS~XXL | 4~48px | 多数一致，hero spacing=40 非令牌 | △ 部分 |
| RadiusSM~Full | 8~9999px | 完全一致 | ✓ |
| DurationFast~Breathing | 100~1200ms | 多数一致，SCVinylWidget 呼吸 24s | ✗ 严重不一致 |
| 毛玻璃 (iOS17) | backdrop-filter | SCGlassWidget 仅 WA_StyledBackground | ✗ 未实现 |
| 自动隐藏控件 (沉浸式) | 2 秒 | 实际 3 秒 | △ 偏差 |
| 键盘快捷键 Space | 播放/暂停 | HotkeyManager 已注册 | ✓ |
| Esc 退出全屏 | 退出全屏 | FullScreenLyricWidget 已实现 | ✓ |

---

## 九、音乐纯粹性审查（原则十）

| 规则 | 实现情况 | 状态 |
|------|---------|------|
| 控制栏 3 秒自动隐藏 | `m_hideTimer->setInterval(3000)` | ✓ |
| 黑胶惯性旋转 | `kVinylAccel = 0.05` 速度插值 | ✓ |
| 黑胶呼吸效果 (1.000→1.010, 6s) | **未实现**，仅旋转无 scale | ✗ |
| 歌词当前行字重 | `QFont::DemiBold` | ✓ |
| 歌词当前行阴影 | **未实现**，仅 glow 外发光 | △ |
| 歌词当前行发光 | glow 5×5 偏移绘制 | ✓ |
| 歌词当前行字间距 | `setLetterSpacing(0.8)` | ✓ |
| 其他行 opacity 35% | `setAlphaF(0.35)` | ✓ |
| 其他行轻微模糊 | **未实现**，仅透明度+字号差异 | ✗ |
| 滚动跟随当前歌词行 | `verticalScrollBar()->setValue(scrollY)` | ✓ |
| 无评论/分享/社区模块 | 已移除 | ✓ |
| 动画成员变量用 QPointer | m_controlsAnim 裸指针 | ✗ |
| 顶部 backBtn 参与自动隐藏 | topBar 始终可见 | ✗ |

---

## 十、改进路线图

### 立即修复（P0，1-2 周）

1. **OL-001** m_buttonShadows use-after-free — 改用 QPointer 或在 setGraphicsEffect(nullptr) 前移除缓存
2. **EH-001** NetworkWorker 补齐 SSL/超时/error 检查
3. **TS-001** HttpClient shutdown 顺序调整，先 deleteLater 后 quit
4. **TS-002** LocalMusicScanner 后台线程独立 QSqlDatabase 连接
5. **PF-001** SCSongCard QGraphicsOpacityEffect 改为动画结束移除或 QPainter 自绘
6. **HomeWidget 网络超时/错误回退** — 设置 timeoutMs + SCToastWidget 错误提示 + 重试卡片
7. **黑胶呼吸效果** — ImmersivePlayerWidget + SCVinylWidget 双修
8. **greeting 时区 bug** — 改用 `QDateTime::currentDateTime()`
9. **Hero 搜索框挤压** — minWidth 降为 280px
10. **SCSongCard hover 反馈** — 改为 Variant::Glass 或 enterEvent
11. **测试覆盖** — 补齐 6 个核心组件单元测试
12. **Service 越层访问 DB** — 抽取 Repository

### 近期修复（P1，2-4 周）

1. 双网络栈统一到 NetworkService
2. UI 层不再直接访问 NetworkService，创建 HomeService/HistoryService
3. God Object 拆分（MainWindow native 事件 / SettingsWidget 7 Tab）
4. 内容区 setMaximumWidth 移除或断点切换
5. 三个 song section 大屏双栏布局
6. 排行榜卡片语义修正 + signal 类型 qint64
7. topBar 参与自动隐藏
8. 歌词其他行轻微模糊
9. SCPlaylistCard hover 改用 QGraphicsEffect
10. 同步 docs/04 品牌色

### 中期优化（P2，1-2 月）

1. 真正实现 iOS17 毛玻璃（捕获底层 + 高斯模糊 + 半透明叠加）
2. QSS 颜色令牌化（ThemeManager 模板替换）
3. 添加 prefers-reduced-motion 支持
4. C++ 端字体令牌化（移除硬编码 "Microsoft YaHei"）
5. AIDA 补齐 Desire（滚动 parallax）和 Action（CTA）层
6. 进入沉浸式 cinematic 过渡（scale + fade）
7. 歌词逐字高亮（参考 Apple Music）
8. GPU 加速黑胶（QOpenGLWidget 或 QQuickWidget）
9. HomeWidget Model/View 化（24 个 SCSongCard → QListView + Delegate）
10. 文档同步：文件命名规范、品牌色、字号令牌

---

## 十一、审查文件清单

### Qt 客户端源码（已审查）

- `client-qt-desktop/src/ui/HomeWidget.h` / `.cpp` — 652 行，用户重点报告
- `client-qt-desktop/src/ui/ImmersivePlayerWidget.h` / `.cpp` — 784 行，2 个高危发现
- `client-qt-desktop/src/ui/MainWindow.h` / `.cpp` — 817 行，God Object
- `client-qt-desktop/src/ui/SettingsWidget.cpp` — 816 行，God Object
- `client-qt-desktop/src/ui/playbar/PlayerBar.h` / `.cpp`
- `client-qt-desktop/src/ui/playbar/LyricCanvas.h` / `.cpp`
- `client-qt-desktop/src/ui/playbar/LyricOverlay.h` / `.cpp`
- `client-qt-desktop/src/ui/playbar/FullScreenLyricWidget.h`
- `client-qt-desktop/src/ui/widgets/SCGlassWidget.h`
- `client-qt-desktop/src/ui/widgets/SCVinylWidget.h` / `.cpp`
- `client-qt-desktop/src/ui/widgets/cards/SCSongCard.h` / `.cpp` — 36 effect 性能问题
- `client-qt-desktop/src/ui/widgets/cards/SCPlaylistCard.h` / `.cpp`
- `client-qt-desktop/src/ui/widgets/cards/SCQuickCard.h` / `.cpp`
- `client-qt-desktop/src/core/network/HttpClient.cpp` — m_worker 泄漏
- `client-qt-desktop/src/core/network/NetworkService.h` / `.cpp`
- `client-qt-desktop/src/core/thread/NetworkWorker.cpp` — SSL/超时缺失
- `client-qt-desktop/src/core/image/ImageLoader.h` / `.cpp` — 三级缓存 + QHash waiter（合规）
- `client-qt-desktop/src/core/theme/ThemeManager.h` / `.cpp`
- `client-qt-desktop/src/service/analytics/PlaybackStatsService.h` — 越层访问 DB
- `client-qt-desktop/src/service/offline/LocalCache.h` — 越层访问 DB
- `client-qt-desktop/src/service/download/DownloadManager.h` / `DownloadTask.cpp` — 越层 + 绕过 NetworkService
- `client-qt-desktop/src/service/local/LocalMusicScanner.cpp` — 跨线程 DB
- `client-qt-desktop/src/service/updater/AutoUpdater.cpp` — 绕过 NetworkService
- `client-qt-desktop/src/application/ApplicationContext.h` / `.cpp` — DI 规范
- `client-qt-desktop/src/application/PlayerController.h` / `.cpp`
- `client-qt-desktop/src/domain/PlaybackModels.h` / `PlaybackStateMachine.h`
- `client-qt-desktop/src/domain/PlaylistQueue.h`
- `client-qt-desktop/src/ui/PlaylistModel.cpp` / `.h`
- `client-qt-desktop/src/ui/PlaylistDetailWidget.cpp`
- `client-qt-desktop/src/ui/menu/SongContextMenu.cpp`
- `client-qt-desktop/res/theme/theme-dark.qss`
- `client-qt-desktop/src/utils/UIPerfMonitor.h`

### 16 份 docs 文档（原则基线）

- `docs/00_vision.md` — 愿景（性能/响应/同步/可用性/文档/测试 6 大成功标准）
- `docs/01_architecture.md` — 系统架构（Controller→Service→Facade→Mapper 单向依赖）
- `docs/02_design_principles.md` — 10 条设计原则（架构优先→音乐纯粹性）
- `docs/03_module_specification.md` — 模块职责接口
- `docs/04_ui_specification.md` — UI 规范（设计令牌 + 毛玻璃 + 动画 + 组件）
- `docs/05_coding_style.md` — 编码风格（C++/Java/JS/CSS）
- `docs/06_api_design.md` — API 设计
- `docs/07_threading.md` — 线程模型
- `docs/08_error_handling.md` — 错误处理（Result<T> + PlaybackError）
- `docs/09_deployment.md` — 部署
- `docs/10_build_system.md` — 构建系统
- `docs/11_database.md` — 数据库（MySQL + Redis + MinIO）
- `docs/12_testing.md` — 测试（Domain/Core >70%）
- `docs/13_versioning.md` — 版本
- `docs/14_contributing.md` — 贡献
- `docs/15_roadmap.md` — 路线图

---

## 十二、审查总结

### 已合规的优秀实现

1. **ApplicationContext 依赖注入** — 规范，所有核心组件通过 DI 容器构造注入，Singleton 受控
2. **ImageLoader 三级缓存** — QImage 缓存（非 QPixmap）+ QHash waiter 防重复请求 + 专用线程池，完全符合项目硬约束
3. **PlayerController 状态机 + Repository** — 分层清晰，作为唯一播放编排器职责明确
4. **领域 Service 间无跨域直接调用** — LikeService 不调 PlaylistService，通过信号槽解耦
5. **Q_DISABLE_COPY_MOVE / Q_OBJECT / override** — 全项目规范使用
6. **Service → Widget 信号槽使用 Qt::QueuedConnection** — 多数已显式声明（5 处遗漏）
7. **右键菜单集成** — Phase 4-6 修复的 5 个问题（D-001/D-003/D-005/D-006/D-009）已彻底解决

### 系统性问题

1. **测试覆盖严重缺失** — 核心组件零测试，违反文档要求
2. **Service 层越层访问数据库** — 4 个 Service 直接持有 QSqlDatabase
3. **双网络栈冗余** — HttpClient 旧栈与 NetworkService 新栈并存
4. **文档与实现漂移** — 品牌色、文件命名、字号令牌均存在系统性偏差
5. **iOS17 毛玻璃未真正实现** — SCGlassWidget 仅 WA_StyledBackground
6. **黑胶呼吸效果缺失** — ImmersivePlayerWidget + SCVinylWidget 双重违反规范
7. **首页性能瓶颈** — 36 个 QGraphicsOpacityEffect + 30fps 软件渲染 + 高频 event() 重写

### 建议优先级

按 P0 → P1 → P2 顺序修复。P0 12 项中，**OL-001 use-after-free** 和 **PF-001 36 effect** 是用户感知最强的运行时问题；**测试覆盖** 和 **Service 越层** 是长期可维护性的根基；**黑胶呼吸** 和 **greeting 时区** 是产品体验的硬伤。

---

**审查完成。未修改任何源码文件。**
