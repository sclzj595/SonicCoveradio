# SonicCoveradio 路线图

## 概述

本文档定义了 SonicCoveradio 的发展路线图，包括短期、中期和长期目标，以及各阶段的里程碑。

---

## 当前状态

### 已完成（v0.0.1）

- ✅ 后端 SpringBoot 服务框架
- ✅ 用户认证系统（JWT + BCrypt）
- ✅ 网易云音乐代理中间层
- ✅ RedisSearch 全文搜索
- ✅ MinIO 对象存储
- ✅ Qt 桌面客户端基础框架
- ✅ 播放状态机（Playing/Paused/Stopped/Error）
- ✅ 基本 UI 组件（SCButton, SCGlassWidget, SCVinylWidget）
- ✅ Docker Compose 开发环境

---

## 短期目标（2026 Q3）

### Q3-1: 核心播放功能

| 任务 | 状态 | 负责人 | 预计完成 |
|------|------|--------|----------|
| 实现播放链接获取 | ✅ | - | 2026-07 |
| 实现歌词解析和显示 | ✅ | - | 2026-07 |
| 实现播放模式（顺序/单曲循环/随机） | 🚧 | - | 2026-08 |
| 实现播放列表管理 | 🚧 | - | 2026-08 |
| 实现喜欢/收藏功能 | 🚧 | - | 2026-08 |

### Q3-2: 搜索和推荐

| 任务 | 状态 | 负责人 | 预计完成 |
|------|------|--------|----------|
| 完善全文搜索功能 | 🚧 | - | 2026-08 |
| 实现搜索历史记录 | 📋 | - | 2026-08 |
| 实现相关推荐 | 📋 | - | 2026-09 |
| 实现热门榜单 | 📋 | - | 2026-09 |

### Q3-3: UI/UX 优化

| 任务 | 状态 | 负责人 | 预计完成 |
|------|------|--------|----------|
| 沉浸式播放器界面 | 🚧 | - | 2026-07 |
| 黑胶唱片呼吸动画 | ✅ | - | 2026-07 |
| 歌词高亮动画 | 🚧 | - | 2026-08 |
| 控制栏自动隐藏 | 🚧 | - | 2026-08 |
| iOS17 风格毛玻璃效果 | ✅ | - | 2026-07 |

---

## 中期目标（2026 Q4）

### Q4-1: 社交功能（已降级）

> 基于"音乐纯粹性"原则，评论系统已从产品规划中移除。仅保留歌单分享功能。

| 任务 | 状态 | 负责人 | 预计完成 |
|------|------|--------|----------|
| 实现歌单分享（链接复制） | 📋 | - | 2026-10 |

### Q4-2: 跨平台同步

| 任务 | 状态 | 负责人 | 预计完成 |
|------|------|--------|----------|
| 播放进度同步 | ✅ | - | 2026-07 |
| 歌单数据同步 | 📋 | - | 2026-11 |
| 喜欢/收藏同步 | 📋 | - | 2026-11 |
| 播放历史同步 | 📋 | - | 2026-12 |

> **v1.0 同步对齐（2026-07-21 完成）**：
> - Qt SyncCoordinator 字段映射修复（positionMs / activeDeviceName）
> - 播放模式全链路统一（order / loop / random）
> - Qt WebSocket 实时通道（QWebSocket + 心跳 + 指数退避重连）
> - 后端 broadcastState 消息格式标准化（{type, data}）
> - Qt push 携带歌曲元数据（musicName / artist / coverUrl）

### Q4-3: 性能优化

| 任务 | 状态 | 负责人 | 预计完成 |
|------|------|--------|----------|
| Qt 客户端内存优化（≤130MB） | 📋 | - | 2026-10 |
| RedisSearch 响应时间优化（≤50ms） | 📋 | - | 2026-11 |
| 网络请求超时优化（5秒） | 📋 | - | 2026-10 |
| 本地缓存策略优化 | 📋 | - | 2026-12 |

> **v1.1 稳定性加固（2026-07-21 完成）**：
> - NetworkWorker SSL 错误处理（emitReady + lazy-create 两处）
> - NetworkWorker 读取前检查 reply->error()（executeRequest + processHttpReply + doGetRaw）
> - doGetRaw 网络错误/JSON 解析错误的信号分派修复
> - SyncClient WebSocket SSL 错误处理（wss:// 连接支持）
> - 后端 ObjectMapper 单例注入（消除 new ObjectMapper()）

> **v1.2 架构升级 + 安全加固（2026-07-21 完成）**：
>
> **P0 数据一致性修复**：
> - UserPlayStateEntity 表名对齐（sync_state → user_play_state）
> - user_device 表 DDL 补充
> - MusicController 业务逻辑下沉 Service（playNetease 40 行逻辑移入 MusicServiceImpl）
> - MusicController 移除 NeteaseApiFacade 直接依赖
> - 三端 Controller 接口对齐（Web/Qt/Mini 统一 4 接口）
> - MusicServiceImpl 包结构统一（business → music）
> - Flyway 数据库迁移工具引入（V1_0_0 初始脚本）
> - DTO 参数校验增强（@Min/@Max/@Size + 中文 message）
> - 核心 Service 单元测试（PlaySyncServiceImpl LWW 11 用例 + MusicServiceImpl 网易云解析 5 用例）
>
> **安全加固（Critical + Major）**：
> - C-1: WebSocket 握手路径加入 PUBLIC_PATHS，修复 WS 401 问题
> - C-2: LikeServiceImpl 点赞幂等化（捕获 DuplicateKeyException，消除竞态条件）
> - M-1: Refresh Token Redis 黑名单（MD5 hash + TTL 自动清理 + 登出接口）
> - M-2: JWT Secret < 32 字节时抛 IllegalStateException（不再静默零填充降级）
> - M-5: CORS 从配置读取白名单（vibemusic.cors.allowed-origins，默认 * 开发环境）
> - M-10: WebSocketManager.broadcast 加 synchronized(session)（线程安全）
> - M-12: MusicServiceImpl.upsertBySource 的 Redis 同步延迟到事务提交后（afterCommit）
>
> **性能优化（Major）**：
> - M-3: MySQL 降级搜索加 LIMIT 1000 上限（避免全表扫描 OOM）
> - M-4: 评论子回复 LIMIT 3 预览 + replyCount 字段（避免无限加载）
> - MybatisPlusInterceptor 分页插件注册（修复 selectPage 不拼 LIMIT 的隐藏 bug）
> - m-3: rebuildIndex 改为分页批量加载（每批 500 条）
> - m-12: RedisSearch search 方法加 3s 超时（CompletableFuture + get(timeout)）
>
> **Node 代理加固**：
> - M-8: 限流 INCR/EXPIRE 改为 Lua 脚本原子操作
>
> **Qt 客户端加固**：
> - M-9: SyncClient 重连次数上限（10 次后切换 5 分钟慢速重试）
>
> **Vue 前端重构**：
> - M-7+M-11: useSync 改为 Pinia store 单例（消除多实例多连接 + 移除 window 事件广播）
> - m-1: auth.ts refresh 改为静态 import axios
> - m-7: router/index.js → index.ts（TypeScript 类型安全）
>
> **可观测性**：
> - m-9: TraceIdFilter 链路追踪（MDC + X-Trace-Id 响应头）
> - m-11: GlobalExceptionHandler 处理 MethodArgumentNotValidException
>
> **评估后保持现状的 Minor 项（后续迭代）**：
> - m-2: UserContext static 字段（当前用 ThreadLocal 实现，评估后无需修改）
> - m-5: 魔法数字抽常量类（改动面太大，后续全局重构）
> - m-6: ImageLoader 竞态（当前批量+队列机制已足够，QMutex 改动风险大）
> - m-8: Node 日志泄露（当前日志已脱敏 token，评估后无需修改）
> - m-10: PlayerController QStateMachine（架构级重构，后续迭代）
> - m-13: Vue 统一错误提示组件（UI 层重构，后续迭代）
> - m-14: Qt 文件日志（当前 Logger 已支持，配置层调整）
> - m-15: 接口版本管理 /api/v1/（全局路由变更，后续迭代）
> - M-6: Token localStorage（Vue 默认 XSS 防护，短期保持，长期改 HttpOnly Cookie）

---

## 长期目标（2027）

### 2027 Q1: 多音源支持

| 任务 | 状态 | 负责人 | 预计完成 |
|------|------|--------|----------|
| 支持 QQ 音乐 | 📋 | - | 2027-01 |
| 支持酷狗音乐 | 📋 | - | 2027-02 |
| 支持虾米音乐 | 📋 | - | 2027-03 |
| 音源自动切换策略 | 📋 | - | 2027-03 |

### 2027 Q2: 高级功能

> 基于"音乐纯粹性"原则，音效均衡器已从产品规划中移除。专注于提升核心播放体验。

| 任务 | 状态 | 负责人 | 预计完成 |
|------|------|--------|----------|
| 睡眠定时功能 | 📋 | - | 2027-04 |
| 歌词翻译 | 📋 | - | 2027-05 |
| 歌曲识别（Shazam 风格） | 📋 | - | 2027-06 |

### 2027 Q3: 移动端

| 任务 | 状态 | 负责人 | 预计完成 |
|------|------|--------|----------|
| Android 客户端 | 📋 | - | 2027-07 |
| iOS 客户端 | 📋 | - | 2027-08 |
| 移动端 UI/UX 优化 | 📋 | - | 2027-09 |

### 2027 Q4: 开发者平台

> 基于"音乐纯粹性"原则，VIP 会员系统和广告系统已从产品规划中移除。专注于为用户提供纯粹的音乐体验。

| 任务 | 状态 | 负责人 | 预计完成 |
|------|------|--------|----------|
| 数据分析面板 | 📋 | - | 2027-12 |
| API 开放平台 | 📋 | - | 2027-12 |

---

## 里程碑

### MVP 发布（v1.0.0）

| 功能 | 要求 |
|------|------|
| 播放 | 支持播放、暂停、跳过 |
| 搜索 | 支持全文搜索 |
| 歌单 | 支持创建、编辑歌单 |
| 喜欢 | 支持喜欢/取消喜欢 |
| 同步 | 支持基础数据同步 |
| UI | 沉浸式播放器、毛玻璃效果 |

### Beta 发布（v1.5.0）

| 功能 | 要求 |
|------|------|
| 社交 | 分享（评论系统已移除） |
| 推荐 | 个性化推荐 |
| 性能 | 内存 ≤130MB，搜索 ≤50ms |
| 跨平台 | Qt + Vue + 移动端 |

### 正式发布（v2.0.0）

| 功能 | 要求 |
|------|------|
| 多音源 | 网易云 + QQ 音乐 + 酷狗 |
| 高级功能 | 歌词翻译、歌曲识别 |
| 沉浸体验 | 极致的沉浸式播放器体验 |
| 稳定性 | 99.9% 可用性 |

---

## 优先级定义

| 优先级 | 定义 | 示例 |
|--------|------|------|
| P0 | 阻塞性问题，必须修复 | 无法播放、崩溃 |
| P1 | 核心功能，影响用户体验 | 搜索结果不准确、UI 卡顿 |
| P2 | 重要功能，提升用户体验 | 歌词翻译、音效均衡器 |
| P3 | 次要功能，锦上添花 | 主题切换、动画效果 |

---

## 路线图审查清单

- ☑ 短期目标明确且可实现
- ☑ 中期目标与核心价值一致
- ☑ 长期目标符合产品愿景
- ☑ 每个阶段有明确的里程碑
- ☑ 优先级定义清晰
- ☑ 时间线合理
- ☑ 资源分配合理
- ☑ 风险评估已完成