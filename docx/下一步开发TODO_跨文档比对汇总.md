# SonicCoveradio 下一步开发 TODO · 跨文档比对汇总

> 生成日期: 2026-07-11（审阅更新）  
> 数据来源: 9 份产品/设计/架构文档 + 全量代码库扫描  
> 当前进度基准: Iter 1 ✅ + Iter 2 ✅ + Iter 3 ✅ + Iter 4 ✅ + Iter 5 ✅(基本完成)
> 文档状态: **更新完毕，对齐最新代码状态**
>
> 本次审阅关键发现:
> - Web 黑胶惯性旋转：代码存在但有"进入时已播放则不动"的 bug → **2026-07-11 已修复**（nextTick 后主动启动动画）
> - 封面过渡+动态背景 ✅（Qt+Web 双端已完成）
> - LyricCanvas GPU渲染 ✅
> - SCAnimation+SCToastWidget+PlaybackStatsService ✅
> - CommentWidget 孤儿代码 ❌（未被引用，需清理）
> - **Qt PRD 评论模块已删除**（与"音乐纯粹性"原则冲突）
> - **docs/ 目录下 8 个文档已存在**（deployment/build_system/database/testing/versioning/contributing/roadmap/audit_report）
> 
> **2026-07-12 修复关键问题**:
> - **SyncClient 401 错误修复**：LoginWidget 登录成功后同时设置 HttpClient::setToken()，登出时同时清理
> - **Qt 端播放历史跨端同步修复**：PlayerController::playSong() 调用 POST /history/add 上报后端
> - **HistoryWidget**：已调用 GET /history/recent，现在写入和读取统一走后端 API

---

## 〇、已完成项确认（本次会话之前已交付）

### 播放器核心链路
| 功能 | 状态 |
|------|------|
| 状态机 PlaybackStateMachine（12 状态 + Guard） | ✅ |
| Session 生命周期管理 PlaybackSessionManager | ✅ |
| PlayerController 替代 PlayerService | ✅ |
| PlaybackRepository 网络/音源/音质降级 | ✅ |
| 多音源路由（主站/网易云自动切换） | ✅ |
| RetryPolicy 指数退避重试 | ✅ |
| 歌词请求链路（PlaybackRepo → Controller → lyricReady → UI） | ✅ |

### 沉浸式播放器
| 功能 | Web | Qt |
|------|-----|-----|
| 黑胶惯性旋转 + 呼吸效果 | ✅ | ✅ |
| 控制栏自动隐藏 | ✅ | ✅ |
| 当前歌词高亮（动态 active 属性） | ✅ | ✅ |
| 歌词点击跳转进度 | ✅ | ✅ |
| 封面过渡（Fade In/Out + Blur ~600ms） | ✅ | ✅ |
| 动态背景渐变（封面主色提取 + radial gradient） | ✅ | ✅ |
| 长歌词自动换行不截断 | ✅ | ✅ |
| 歌词呼吸动画（opacity 0.92↔1.0, 3s） | ✅ | ✅ m_lyricBreathTimer 已激活 |
| 其他歌词模糊（opacity 35% + blur 0.5px） | ✅ | ✅ applyLyricLineEffect 已实现 |

### 首页 & 搜索
| 功能 | 状态 |
|------|------|
| 首页推荐数据接入（/recommend/home） | ✅ |
| 首页卡片封面图片（ImageLoader 异步加载） | ✅ |
| 网易云式整单播放（搜索列表/最近播放/推荐歌单） | ✅ |
| RedisSearch 三级降级搜索 | ✅ |
| 搜索历史 + 热搜榜 | ✅ |

### 客户端基础设施
| 功能 | 状态 |
|------|------|
| 深色模式图标对比度 | ✅ |
| 播放列表菜单现代化（毛玻璃 iOS 风格） | ✅ |
| NetworkService bizCode 注入兼容 | ✅ |
| PlayerController 快速切歌不阻塞 | ✅ |
| 后端歌单 sourceId 查询网易云歌单 | ✅ |

### 桌面核心能力
| 功能 | 状态 |
|------|------|
| LocalMusicScanner 本地音乐扫描 | ✅ |
| OfflineModeManager 断网检测 + URL 缓存 | ✅ |
| DownloadManager 多线程下载 + 队列管理 | ✅（代码已实现，UI待完善） |
| DownloadWidget 下载列表 UI | ✅（基础框架完成） |
| LocalMusicWidget 本地音乐展示 | ✅ |
| AutoUpdater 自动更新 | ✅（编译通过） |

---

## 一、待开发功能（按优先级排序）

### 🔴 P0 — 沉浸式播放器视觉补齐（剩余）

根据 `沉浸式播放器设计方案.md`、`沉浸式播放器优化方案.md`、`沉浸式播放器PRD.md`：

| # | 任务 | 端 | 工作量 | 文件 |
|---|------|-----|--------|------|
| 1 | **其他歌词模糊效果**（opacity 35% + QGraphicsBlurEffect blur 0.5~1px） | Qt | 0.5d | `ImmersivePlayerWidget::applyLyricLineEffect()` 已有壳，补实现 |
| 2 | **歌词呼吸动画**（opacity 0.92→1.0, 3s 周期，激活现有 m_lyricBreathTimer） | Qt | 0.5d | `ImmersivePlayerWidget.cpp` (框架已就绪) |
| 3 | ~~封面过渡动画~~ | ✅ | — | `startCoverTransition()` 已实现 (Qt+Web) |
| 4 | ~~动态背景渐变~~ | ✅ | — | `extractDominantColor()+applyBackgroundGradient()` 已实现 (Qt+Web) |

### 🔴 P0 — 歌词体验增强（剩余）

| # | 任务 | 端 | 工作量 | 文件 |
|---|------|-----|--------|------|
| 5 | ~~歌词 GPU 渲染 LyricCanvas~~ | ✅ | — | `ui/playbar/LyricCanvas.cpp/.h` 已实现，QPainter+QPixmap 双缓冲 |
| 6 | **SearchWidget 搜索历史接入后端 API**（替换本地 SQLite 缓存） | Qt | 0.5d | `SearchWidget.cpp` + `SearchService.cpp` |

### 🔴 P0 — 跨端同步修复（已完成）

> 修复 Qt 端与 Vue 端播放历史数据不一致问题

| # | 任务 | 端 | 工作量 | 文件 |
|---|------|-----|--------|------|
| 7 | ~~SyncClient 401 错误修复~~ | ✅ | — | `LoginWidget.cpp` 登录成功后同时设置 HttpClient::setToken() |
| 8 | ~~Qt 端播放历史上报后端~~ | ✅ | — | `PlayerController::recordPlayHistory()` 调用 POST /history/add |
| 9 | ~~登出时清理 HttpClient token~~ | ✅ | — | `MainWindow.cpp` 两处登出逻辑都已修复 |

### 🔴 P0 — 音乐纯粹性：移除社区噪音

> 原则：一切围绕"听音乐"。评论/社交动态/用户关注遵循极简→移除策略

| # | 任务 | 端 | 工作量 | 说明 |
|---|------|-----|--------|------|
| 10 | **移除 Qt CommentWidget 孤儿代码** | Qt | 0.25d | `ui/comment/` 下 2 文件未被任何地方引用，死代码 |
| 11 | **移除或隐藏 Vue CommentModal 入口** | Web | 0.25d | 当前 CommentModal.vue 存在，需确认无可见入口 |

### 🟡 P1 — 交互增强

根据 `沉浸式播放器优化方案.md` §2.3、`沉浸式播放器PRD.md` §4.2：

| # | 任务 | 端 | 工作量 | 文件 |
|---|------|-----|--------|------|
| 9 | ~~按钮接近交互 Proximity~~ | ✅ | — | `ImmersivePlayerWidget::updateButtonProximity()` 已实现，鼠标距离80px内 Scale 1.0→1.15 + Shadow 增强 |
| 10 | ~~进度条 hover 时间浮窗~~ | ✅ | — | `m_progressTip` 已实现，鼠标悬停进度条时显示时间标签 |

### 🟡 P1 — 桌面核心能力补齐

| # | 任务 | 端 | 工作量 | 说明 |
|---|------|-----|--------|------|
| 11 | **下载列表 UI 完善**（连续态更新、断点续传交互） | Qt | 1d | `DownloadWidget`/`DownloadManager` 基础框架已完成 |

### 🟡 P1 — 搜索闭环补全

| # | 任务 | 端 | 工作量 | 文件 |
|---|------|-----|--------|------|
| 12 | **SearchWidget 搜索历史接入后端 API**（替换本地 SQLite 缓存） | Qt | 0.5d | `SearchWidget.cpp` + `SearchService.cpp` |

### 🟢 P2 — 基础设施完善

根据 `下一步产品计划_全链路比对.md` Iter 3：

| # | 任务 | 端 | 工作量 | 文件 |
|---|------|-----|--------|------|
| 13 | ~~SCAnimation 统一动画框架~~ | ✅ | — | `ui/animation/SCAnimation.cpp/.h` 已实现 |
| 14 | ~~SCToastWidget 统一通知组件~~ | ✅ | — | `ui/widgets/SCToastWidget.cpp/.h` 已实现 |
| 15 | **ImageLoader 三级缓存升级**（QPixmapCache + disk cache + network） | Qt | 1d | `core/image/ImageLoader.h/.cpp` |
| 16 | ~~Qt 端 PlaybackStatsService 播放统计~~ | ✅ | — | `core/analytics/PlaybackStatsService.cpp/.h` 已实现 |
| 17 | **后端 playback_stats 表 + 服务** | Backend | 2d | 新建表 + Service，与 Qt 端统计打通 |

### 🟢 P2 — 架构治理

| # | 任务 | 端 | 工作量 | 说明 |
|---|------|-----|--------|------|
| 18 | PlayerController 信号签名迁移 Song 领域对象 | Qt | 1d | QJsonObject→Song，对齐设计文档 §4.2 |
| 19 | 后端 RecommendService 独立层（Strategy 模式） | Backend | 1.5d | Controller 直调 Facade→独立 Service |
| 20 | ImmersivePlayerWidget 行数治理（拆 ToneArmWidget） | Qt | 1d | 当前 ~900+ 行，按规范不超过 800 行 |

### 🟢 P2 — 跨端扩展

| # | 任务 | 端 | 工作量 |
|---|------|-----|--------|
| 21 | 微信小程序（Iter 6，暂缓） | 小程序 | 8d |
| 22 | 歌单链接复制（极简分享，非社交分享） | Qt+Web | 0.5d |

---

## 二、优先级矩阵

```
优先级      任务编号                    理由
──────────────────────────────────────────────────────────────
P0 (本周)    1-8  沉浸式播放视觉补齐+音乐纯粹性          产品核心体验+Apple Music原则
P1 (下周)    9-12 交互增强+桌面能力                      用户体验提升
P2 (后续)   13-22 基础设施升级+架构治理+跨端扩展         投入回报率高
```

---

## 三、分周迭代计划

### Week 1：播放器视觉补齐 + 社区噪音清理（P0，~3d）

```
Day 1:    其他歌词模糊 (#1) + 歌词呼吸动画 (#2)
Day 2:    SearchWidget 搜索历史接入 API (#6)
Day 3:    移除 Qt 孤儿 CommentWidget (#7) + 审查 Vue 评论入口 (#8)
```

**验收标准**：
- 播放时其他歌词行 blur(0.5px) + opacity(35%)
- 当前歌词行 opacity 呼吸(0.92→1.0, 3s)
- 搜索历史跨端同步
- Qt CommentWidget 已删除，Vue 评论区无可见入口

### Week 2：交互增强 + 下载UI（P1，~3d）

```
Day 1-2: Proximity 接近交互 (#9) + 进度条 hover 浮窗 (#10)
Day 3:   下载列表 UI 完善 (#11) + SearchWidget (#12)
```

**验收标准**：
- 鼠标接近按钮时 scale 1.0→1.1 + shadow 0→10px
- 进度条鼠标悬停显示时间戳
- 下载管理器完整流程可用
- 搜索历史跨端同步

### Week 3+：基础设施 + 架构治理（P2）

```
后端 playback_stats 表 (#17) → Signal 签名迁移 (#18) → RecommendService (#19) → 行数治理 (#20) → 歌单复制 (#22)
```

```
Day 1-2: SCAnimation + SCToastWidget（#13, #14）
Day 3-4: ImageLoader 三级缓存（#15）
Day 5:   播放统计埋点（#16）
```

---

## 四、风险提示

| 风险 | 等级 | 说明 |
|------|------|------|
| LyricCanvas GPU 兼容性 | 中 | QOpenGLWidget 在部分 GPU 驱动可能失败，降级方案：QPainter + QPixmap 双缓冲 |
| 封面主色提取性能 | 低 | 仅提取一次，非实时；QImage 缩小到 16×16 采样，毫秒级 |
| 下载管理器线程安全 | 中 | QThreadPool + QNetworkAccessManager，需严格按 DownloadManager 设计模式实现 |
| 播放统计后端未同步 | 中 | 当前 Qt 端统计仅本地，后续需同步到 SpringBoot 统计接口 |

---

> **文档结束**  
> 下一步：对齐后开始 Week 1 开发。先从 P0 视觉补齐开始。
