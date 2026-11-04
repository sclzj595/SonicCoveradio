# RFC-016: 跨端播放同步 (Cross-Device Play Sync) 开发说明书

| 字段 | 值 |
|---|---|
| 文档编号 | 16 |
| 文档类型 | RFC / 开发说明书 (Engineering Spec) |
| 状态 | Draft v0.3 — 可插拔缓存版 (按二轮评审意见再精简) |
| 作者 | Backend Architecture Team |
| 创建日期 | 2026-07-20 |
| 修订日期 | 2026-07-20 (v0.3: Redis 可插拔 + 设备心跳节流 + 删除 state_ack + 一人一条状态) |
| 评审人 | (待指定) |
| 关联文档 | `01_architecture.md` / `03_module_specification.md` / `06_api_design.md` / `11_database.md` |
| 关联代码 | `backend-springboot/.../playsync/` · `client-qt-desktop/src/service/sync/` · `frontend-vue-web/src/api/modules/history.js` |

---

## v0.3 修订说明 (相对 v0.2,二轮评审)

| 变更项 | v0.2 (旧) | v0.3 (新) | 理由 |
|---|---|---|---|
| **Redis 定位** | 默认组件 (cache-enabled=true) | **可插拔组件** `@ConditionalOnProperty(play-sync.cache.enabled=true)` | 单机/小用户量无需启动 Redis;10 万用户再 enable,业务代码零改动 |
| **设备心跳 UPDATE 频率** | 每次 WS heartbeat (30s) 都 UPDATE | **节流: last_seen 距上次 UPDATE ≥ 30s 才落库** | 减少 MySQL 写入压力,内存记 lastSeenAt,达到阈值才 UPDATE |
| **WebSocket state_ack 消息** | 客户端确认已处理某 version | **删除** | 状态同步非 MQ/订单/支付,5s 后下一次 push 即覆盖,ACK 价值有限 |
| **user_play_state 表语义** | 主键 user_id (隐含一人一条) | **明确文档化**: PRIMARY KEY(user_id),一人一条最新状态,绝不允许多条 | resume 逻辑简洁,避免历史状态污染 |
| **PlaySyncCache 抽象** | RedisTemplate 内联在 Service | **抽出 `PlaySyncCache` 接口 + NoOpCache/RedisCache 实现** | 可插拔的基础,业务层不感知缓存存在 |
| `/v1/sync/ack` REST 接口 | 保留 | **删除** | 同 state_ack,无业务价值 |

**v0.3 核心架构(可插拔缓存版)**:

```
                Controller
                    ↓
              PlaySyncService
                    ↓
            PlayStateRepository (MySQL)  ←  事实来源 (永远一人一条)
                    ↓
              ┌─────────────┐
              ▼             ▼
     PlaySyncCache      WebSocketManager
     (可插拔接口)         (单机内存广播)
        │     │
        ▼     ▼
   NoOpCache  RedisCache
   (默认)     (@ConditionalOnProperty)
```

**业务层 `PlaySyncService` 只依赖 `PlaySyncCache` 接口**,Spring 根据配置注入 `NoOpCache`(默认,无操作)或 `RedisCache`(可插拔)。开关 Redis 无需改一行业务代码。

---

## v0.2 修订说明 (相对 v0.1)

按评审意见大幅删繁就简,核心变更:

| 变更项 | v0.1 (旧) | v0.2 (新) | 理由 |
|---|---|---|---|
| 事实来源 (Source of Truth) | Redis Hash | **MySQL 单表** | 状态数据 100~200B,更新频率低(5s/次),MySQL UPDATE 几千/s 无压力 |
| Redis 职责 | Hash + ZSet + Pub/Sub + Stream + Seq + Meta + Lua | **仅作可选缓存 (30s TTL)** | 删除 6 种 Redis 数据结构 |
| 跨节点广播 | Redis Pub/Sub | **删除**,单机直接广播 | 当前单节点 SpringBoot,无需 Pub/Sub;后续多节点再加 |
| Redis Stream (synckbk) | 事件流回放 | **删除** | 状态同步只关心最新值,不关心历史 |
| LWW 实现 | Redis INCR version + device seq | **MySQL `version` 字段 + `updated_at` 乐观锁** | 用 SQL 一行 UPDATE 解决 |
| 设备管理 | Redis ZSet + Meta Hash + TTL | **MySQL `user_device` 表,WS 连接/断开直接 UPDATE** | 标准企业设计 |
| CircuitBreaker | Closed/Open/Half-Open 状态机 | **删除** | 同步失败天然降级(播放不受影响),无需熔断器 |
| DDD 抽象 | Aggregate/ValueObject/Command/Strategy/Decision/Repository | **简化为 3 个对象**: `PlaySyncState` / `Device` / `PlaySyncService` | 同步模块无需重型 DDD |
| 复杂度估算 | 100% | **下降 ~40%** | — |

**新架构(极简版)**:

```
Controller
    ↓
PlaySyncService
    ↓
PlayStateRepository (MySQL)  ←  事实来源
    ↓ (可选)
RedisCache (30s TTL)         ←  仅缓存 poll 结果
    ↓
WebSocketManager             ←  单机直接广播给同用户其他 session
```

**同步流程**:

```
Qt → POST /v1/sync/push → MySQL UPDATE → (失效缓存) → WebSocketManager.broadcast → 其它客户端
```

---

## 目录

- [1. 需求理解确认](#1-需求理解确认)
- [2. 现状评估](#2-现状评估)
- [3. 设计哲学](#3-设计哲学)
- [4. 总体架构](#4-总体架构)
- [5. 数据模型](#5-数据模型)
- [6. API 设计 (v1)](#6-api-设计-v1)
- [7. 后端实现规范](#7-后端实现规范)
- [8. Qt 客户端实现规范](#8-qt-客户端实现规范)
- [9. Vue 客户端实现规范](#9-vue-客户端实现规范)
- [10. 核心交互流程](#10-核心交互流程)
- [11. 性能估算](#11-性能估算)
- [12. 可观测性](#12-可观测性)
- [13. 测试策略](#13-测试策略)
- [14. 任务拆解与里程碑](#14-任务拆解与里程碑)
- [15. 风险与未决事项](#15-风险与未决事项)
- [16. 参考资料](#16-参考资料)

---

## 1. 需求理解确认

### 1.1 需求复述

构建**跨端数据同步**能力,实现同一账号在 Web / Qt Desktop / (后续 Mini App) 三端的:

1. **播放历史同步** —— 在 A 端播放过的歌曲,B 端打开后能在"最近播放"看到。
2. **播放进度同步(跨端续播)** —— 在 A 端播放到 `mm:ss` 时切到 B 端,B 端能从相同位置继续播放。对标网易云音乐"上次播放设备 / 继续播放"体验。
3. **播放状态同步** —— 当前曲目、播放/暂停状态、播放模式(顺序/单曲循环/随机)在多端可见且可由用户主动接管。
4. **设备可见性** —— 用户能在任一端看到"我的账号正在哪些设备上播放",并支持"在其他设备继续播放"的接管交互。

### 1.2 关键假设 `[Assumption]`

| 编号 | 假设 | 影响 | 需澄清 |
|---|---|---|---|
| A1 | 同一账号**同时在线设备数 ≤ 5** | 设备列表规模可控 | ☐ |
| A2 | 同步粒度为**秒级**而非帧级(对标网易云) | 推送频率与协议选择 | ☐ |
| A3 | 用户期望**手动确认续播**(弹窗"继续从 xx:xx 播放?")而非自动跳转 | UI 交互设计 | ☐ |
| A4 | **离线期间**的播放进度,在重新联网后批量补传 | 离线队列设计 | ☐ |
| A5 | 跨端**播放模式不强制同步**(每端独立),但可查看 | 简化协议 | ☐ |
| A6 | 后端推送通道使用 **WebSocket**(原生 Spring),不引入 Netty/STOMP | 部署简单 | ☐ |
| A7 | Mini App 端本期**只读**远端状态(只 poll,不 push) | 范围裁剪 | ☐ |
| A8 | **当前后端为单节点部署**,WS 广播无需跨节点 | 删除 Pub/Sub 的前提 | ☐ |

### 1.3 六维问题澄清

| 维度 | 目标值 | 说明 |
|---|---|---|
| **QPS (push)** | 单用户 0.2 QPS (5s 节流),1k 在线 → 200 QPS | MySQL UPDATE 单机几千/s,无压力 |
| **QPS (poll)** | WS 在线无 poll,断线兜底 poll 5s 一次 | Redis 缓存命中后 poll < 5ms |
| **数据量** | 单用户状态 ≈ 200B,1 万用户 ≈ 2MB | MySQL 单表千万行无压力 |
| **P99 延迟** | push < 200ms,poll < 100ms (缓存命中) / < 300ms (回源),WS 推送 < 500ms | 优于网易云 1~2s |
| **一致性** | **最终一致 + MySQL `version` 乐观锁 (LWW)** | 单一事实来源,无分布式冲突 |
| **可用性 SLA** | 99.9% (同步功能降级不影响主播放) | 同步失败必须静默降级,不能阻塞播放 |
| **安全合规** | 复用现有 JWT,设备 ID 不泄露 PII | 无新增鉴权 |

---

## 2. 现状评估

### 2.1 已有代码资产盘点

#### 2.1.1 后端 (`backend-springboot`)

| 文件 | 现状 | 评价 |
|---|---|---|
| [PlaySyncController.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/controller/common/PlaySyncController.java) | `POST /sync/push` + `GET /sync/poll`,入参 `Map<String,Object>` | ⚠️ 弱类型,无 DTO/VO,需重构 |
| [PlaySyncService.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/service/playsync/PlaySyncService.java) | 接口 `push`/`poll` | ✅ 接口清晰 |
| [PlaySyncServiceImpl.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/service/impl/playsync/PlaySyncServiceImpl.java) | 直接持有 `RedisTemplate`,Redis Hash + TTL 24h | ⚠️ 改为 MySQL 主路径 |
| [SyncConfigController.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/controller/common/SyncConfigController.java) | `GET/PUT /sync/config` | ✅ 可复用 |
| [SyncConfigServiceImpl.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/service/impl/sync/SyncConfigServiceImpl.java) | MySQL `user_sync_config` 6 开关 | ✅ 可复用 |
| [UserSyncConfigEntity.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/entity/business/UserSyncConfigEntity.java) | 表结构完整 | ✅ 可复用 |
| `application.yml` | `vibemusic.play-sync.poll-interval-ms: 1000` | ⚠️ 与 Qt `kPollIntervalMs = 5000` 不一致,统一为 5000 |

#### 2.1.2 Qt 客户端 (`client-qt-desktop`)

| 文件 | 现状 | 评价 |
|---|---|---|
| [SyncClient.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/service/sync/SyncClient.h) | 5s QTimer 轮询,设备 ID 持久化到 QSettings | ⚠️ 需加 WS + 离线队列 |
| [SyncCoordinator.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/application/SyncCoordinator.h) | 连接 SyncClient ↔ PlayerBar | ⚠️ 需加续播交互 + 平滑 seek |
| [ApplicationContext.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/application/ApplicationContext.h) | 已注入 `SyncClient*` | ✅ 注入点已就位 |
| [PlayerController.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/application/PlayerController.h) | 已有 `savePlayState()` / `resumeLastPlay()` | ✅ 续播落地点 |
| [PlayHistoryReporter.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/application/PlayHistoryReporter.h) | 已有 `recordSongStarted/Ended/Skipped(positionMs)` | ✅ 进度钩子已存在 |
| [PlaybackModels.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/domain/PlaybackModels.h) | 已有 `Song`/`PlaybackUrl` 强类型 | ✅ 可扩展 `PlaySyncState` |
| [HttpClient.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/core/network/HttpClient.h) | Facade 模式,UI ↔ IO 线程 | ✅ 复用 |

#### 2.1.3 Vue 客户端 (`frontend-vue-web`)

| 文件 | 现状 | 评价 |
|---|---|---|
| [store/player.js](file:///g:/GitLocal/lzjGlobalVideo/frontend-vue-web/src/store/player.js) | Pinia,已有 `currentTime`/`isPlaying`/`playMode` | ✅ 同步钩子点已存在 |
| [api/modules/history.js](file:///g:/GitLocal/lzjGlobalVideo/frontend-vue-web/src/api/modules/history.js) | 仅有 history 接口 | ❌ 需新增 sync API |
| [api/request.js](file:///g:/GitLocal/lzjGlobalVideo/frontend-vue-web/src/api/request.js) | axios 实例,已注入 `Terminal-Type: web` | ✅ 复用 |
| `composables/useEventBus.js` | 已有事件总线 | ✅ 复用 |

### 2.2 现状缺陷矩阵

| # | 缺陷 | 严重度 | v0.2 方案 |
|---|---|---|---|
| D1 | DTO 使用 `Map<String,Object>`,无契约 | 🔴 高 | 强类型 DTO/VO |
| D2 | 纯 5s 轮询,无实时通道 | 🔴 高 | REST + WebSocket 双通道 |
| D3 | 无 LWW,并发 push 覆盖不可预测 | 🔴 高 | MySQL `version` 乐观锁 |
| D4 | 无设备列表 | 🔴 高 | MySQL `user_device` 表 |
| D5 | 无续播交互 | 🔴 高 | ContinuePlaybackDialog |
| D6 | Vue 端完全无 sync 代码 | 🔴 高 | 新增 sync 模块 |
| D7 | Qt 收到远端进度直接 seek,无平滑过渡 | 🟡 中 | 阈值 seek (<3s 平滑 / ≥3s 直接) |
| D8 | 无离线补偿 | 🟡 中 | Qt QSettings 离线队列 |
| D9 | 无幂等键 | 🟡 中 | (reqId 去重,可选) |
| D10 | application.yml 与 Qt poll-interval 不一致 | 🟡 中 | 统一为 5000ms |
| D11 | 无测试 | 🟡 中 | 单元 + 集成测试 |
| D12 | 无监控 | 🟢 低 | Prometheus 指标 |
| D13 | API 未版本化 | 🟢 低 | `/v1/sync/*` 前缀 |

### 2.3 痛点量化(对标网易云)

| 体验指标 | 网易云 | 本项目现状 | 本方案目标 |
|---|---|---|---|
| 跨端续播延迟 | 1~2s | 0~5s | < 500ms (WS) / < 5s (poll 兜底) |
| 设备列表可见 | ✅ | ❌ | ✅ |
| 续播提示弹窗 | ✅ | ❌ | ✅ |
| 进度同步平滑度 | ✅ 渐进 | ❌ 跳跃 | ✅ 渐进 + 阈值跳转 |
| 离线补偿 | ✅ | ❌ | ✅ |

---

## 3. 设计哲学

### 3.1 核心原则

| 原则 | 含义 | 反例 |
|---|---|---|
| **MySQL 为事实来源 (Source of Truth)** | 所有状态以 MySQL 为准,Redis 仅作可选缓存 | ❌ Redis Hash 作主存储 |
| **最终一致 + LWW** | 接受短时多端不一致,以 MySQL `version` 收敛 | ❌ 2PC 强一致 |
| **设备自治** | 每端有播放决策权,远端状态仅作"建议" | ❌ 服务端强制覆盖本地 |
| **用户优先** | 用户主动操作 > 自动同步;关键动作必须确认 | ❌ 后台自动 seek 中断用户 |
| **同步降级** | 同步失败静默降级,绝不阻塞主播放 | ❌ 同步异常弹错误框 |
| **删繁就简** | 能用一行 SQL 解决,不引入 Redis 数据结构 | ❌ Lua/INCR/ZSet/Pub-Sub 全套 |
| **强类型契约** | 所有 API 用 DTO/VO,字段编译期校验 | ❌ `Map<String,Object>` |

### 3.2 用户体验铁律(对标网易云)

1. **打开 B 端的瞬间** —— 1 秒内显示"上次在 [设备名] 播放到 `mm:ss`"的浮层提示。
2. **用户点击"继续播放"** —— B 端从 `mm:ss` 平滑恢复(< 3s 渐进过渡,≥ 3s 直接 seek + loading)。
3. **用户点击"忽略"** —— 5 分钟内不重复弹窗打扰。
4. **A 端正在播放时 B 端打开** —— A 端不暂停(网易云做法),B 端默认不抢播,只显示提示。
5. **设备列表入口** —— 播放栏侧边/设置页提供"我的设备"入口,显示在线设备 + 最近活跃设备。
6. **进度同步频率** —— 仅在 `play` / `pause` / `seek` / `ended` / `切歌` / `每 5s 周期心跳` 时机 push;避免高频上报。

### 3.3 简化决策记录(响应评审)

| 评审意见 | 采纳 | v0.2 处理 |
|---|---|---|
| Redis 比例太高,改 MySQL 为事实来源 | ✅ | MySQL `user_play_state` 单表,Redis 仅作 30s 缓存 |
| 删除 Redis Pub/Sub | ✅ | 单机直接广播,多节点再加 |
| 删除 Redis Stream | ✅ | 状态只关心最新值,无需回放 |
| LWW 用 MySQL version + updated_at | ✅ | 单字段乐观锁,一行 UPDATE 解决 |
| DeviceRegistry 过重,改 MySQL | ✅ | `user_device` 表 + WS 连接/断开 UPDATE |
| 保留 OfflineQueue | ✅ | Qt QSettings 持久化 |
| 删除 CircuitBreaker | ✅ | 同步失败天然降级,无需状态机 |
| 保留 Poll + WebSocket | ✅ | WS 断开自动降级为 poll |
| 简化 DDD | ✅ | 仅 3 个核心对象 |

---

## 4. 总体架构

### 4.1 系统架构图 (ASCII)

```
┌─────────────────────────────────────────────────────────────────────────┐
│                            客户端层 (Clients)                            │
│                                                                         │
│   ┌──────────────────┐   ┌──────────────────┐   ┌──────────────────┐  │
│   │  Qt Desktop      │   │  Vue Web         │   │  Mini App (后续) │  │
│   │  ┌────────────┐  │   │  ┌────────────┐  │   │  ┌────────────┐  │  │
│   │  │SyncCoord.  │  │   │  │useSync     │  │   │  │useSync(RO) │  │  │
│   │  │SyncClient  │  │   │  │  composable│  │   │  │(poll only) │  │  │
│   │  │WS Client   │  │   │  │WS Client   │  │   │  │            │  │  │
│   │  │OfflineQueue│  │   │  │OfflineQueue│  │   │  │            │  │  │
│   │  └────────────┘  │   │  └────────────┘  │   │  └────────────┘  │  │
│   └────────┬─────────┘   └────────┬─────────┘   └────────┬─────────┘  │
└────────────┼──────────────────────┼──────────────────────┼────────────┘
             │                      │                      │
             │ ① REST: /v1/sync/*   │                      │
             │ ② WS:   /ws/sync     │                      │ ① REST only
             │ ③ JWT Bearer         │                      │
             ▼                      ▼                      ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                          接入层 (Nginx)                                  │
│   • TLS 终结  • /v1/sync/* → Spring MVC  • /ws/sync → WS Upgrade       │
│   • 限流: 单用户 10 QPS (push)  • 限流: 单 IP 100 连接 (WS)              │
└────────────────────────────┬────────────────────────────────────────────┘
                             │
                             ▼
┌─────────────────────────────────────────────────────────────────────────┐
│                  应用层 (Spring Boot 单节点 8081)                        │
│                                                                         │
│   ┌─────────────────────────────────────────────────────────────┐      │
│   │  Controller                                                  │      │
│   │  • PlaySyncController    (/v1/sync/push|poll|devices|resume)│      │
│   │  • SyncConfigController  (/v1/sync/config)                  │      │
│   │  • PlaySyncWSHandler     (/ws/sync — TextWebSocketHandler)  │      │
│   └──────────────────────────┬──────────────────────────────────┘      │
│                              ▼                                          │
│   ┌─────────────────────────────────────────────────────────────┐      │
│   │  PlaySyncService  (业务编排,唯一入口)                       │      │
│   │  • push / poll / resume / listDevices                       │      │
│   │  • LWW 仲裁 (MySQL version)                                 │      │
│   └──────┬───────────────────────────────┬──────────────────────┘      │
│          ▼                               ▼                             │
│   ┌──────────────────┐         ┌──────────────────────┐               │
│   │ PlayStateRepo    │         │ WebSocketManager     │               │
│   │ (MyBatis-Plus)   │         │ (单机内存 Map)        │               │
│   │                  │         │                      │               │
│   │ user_play_state  │         │ userId → sessions    │               │
│   │ user_device      │         │ broadcast(userId,vo) │               │
│   └────────┬─────────┘         └──────────────────────┘               │
│            │                                                            │
│            ▼ (可选,缓存 poll 结果)                                     │
│   ┌──────────────────┐                                                 │
│   │ Redis Cache      │   playsync:{uid} → PlaySyncStateVO              │
│   │ TTL 30s          │   仅 poll 路径走缓存,push 直接失效              │
│   └──────────────────┘                                                 │
└────────────────────────────┬────────────────────────────────────────────┘
                             │
              ┌──────────────┼──────────────┐
              ▼              ▼              ▼
        ┌──────────┐   ┌──────────┐   ┌──────────┐
        │  MySQL   │   │  Redis   │   │ (MinIO)  │
        │          │   │ (可选)   │   │  (N/A)   │
        │ user_    │   │          │   └──────────┘
        │  play_   │   │ 缓存      │
        │  state   │   │ 30s TTL  │
        │ user_    │   │          │
        │  device  │   └──────────┘
        │ user_    │
        │  sync_   │
        │  config  │
        │ user_    │
        │  history │
        └──────────┘
```

### 4.2 分层依赖图

```
                ┌──────────────┐
                │  Controller  │  (HTTP + WS 入口)
                └──────┬───────┘
                       │ 单向依赖
                ┌──────▼───────┐
                │   Service    │  (PlaySyncService,业务编排)
                └──────┬───────┘
                       │ 单向依赖
              ┌────────┴────────┐
              ▼                 ▼
      ┌──────────────┐  ┌──────────────────┐
      │ Repository   │  │ WebSocketManager │  (纯内存,无外部依赖)
      │ (Mapper)     │  │                  │
      └──────┬───────┘  └──────────────────┘
             │
      ┌──────▼───────┐
      │  MySQL       │  (事实来源)
      │  + Redis Cache│  (可选,30s TTL)
      └──────────────┘
```

> **硬约束**:
> 1. `PlaySyncService` 是同步域唯一业务入口,`SyncConfigService` 独立管开关,互不耦合。
> 2. WebSocket 推送通过 `WebSocketManager` 内存 Map 实现,**单机直连**,不引入 Pub/Sub。
> 3. Redis 仅在 `poll` 路径作缓存,`push` 路径直接失效缓存 (`DEL playsync:{uid}`),不参与写主路径。
> 4. DTO/VO/Entity 完全隔离,禁止 Entity 透传到 Controller。
> 5. 单节点 SpringBoot 部署,后续扩展到多节点时**再加** Redis Pub/Sub 跨节点广播(届时仅需扩展 `WebSocketManager.broadcast`)。

### 4.3 部署架构

```
                ┌──────────────────────────┐
                │   Nginx (LB + TLS)       │
                │   - /v1/sync/* → 8081    │
                │   - /ws/sync    → 8081   │
                └─────────────┬────────────┘
                              │
                ┌─────────────▼────────────┐
                │  Spring Boot 单节点 :8081 │
                │  • REST + WebSocket       │
                │  • WebSocketManager 内存  │
                └─────┬──────────────┬─────┘
                      │              │
                ┌─────▼─────┐  ┌─────▼─────┐
                │  MySQL    │  │  Redis    │
                │  (主从)   │  │  (可选)   │
                │  事实来源  │  │  缓存      │
                └───────────┘  └───────────┘
```

**后续扩展(多节点)**: 当 SpringBoot 扩展到 4/8/16 节点时,`WebSocketManager.broadcast` 改造为 Redis Pub/Sub 跨节点广播,业务层 `PlaySyncService` 无需变更。这是单一职责的扩展点。

### 4.4 技术选型矩阵

| 决策点 | 选项 A | 选项 B | 选择 | 理由 |
|---|---|---|---|---|
| 事实来源 | MySQL | Redis Hash | **MySQL** | 状态数据小、更新频率低,MySQL UPDATE 几千/s 无压力;Redis 不可达时仍可服务 |
| 实时通道 | WebSocket | SSE | **WebSocket** | 双向通信,支持心跳和 ACK |
| WebSocket 框架 | Spring 原生 `TextWebSocketHandler` | Netty/STOMP | **Spring 原生** | 部署简单,1k QPS Spring 足够 |
| WS 跨节点广播 | Redis Pub/Sub | Kafka | **本期不做** | 单节点无需;多节点再加 Pub/Sub |
| 缓存 | Redis 30s TTL | 无缓存 | **Redis 30s TTL** | poll 高频场景减轻 MySQL 压力;push 时主动失效 |
| 设备管理 | MySQL 表 | Redis ZSet | **MySQL** | WS 连接/断开直接 UPDATE,标准企业设计 |
| LWW 实现 | MySQL `version` 字段 | Redis INCR | **MySQL** | 一行 UPDATE 搞定,无需 Lua/INCR |
| 离线补偿 | 客户端本地队列 | 服务端 Kafka | **客户端本地队列** | 离线场景服务端不可达,本地队列最自然 |
| 冲突解决 | LWW + version | CRDT | **LWW** | 同步语义简单 |
| 熔断器 | Resilience4j | 无 | **无** | 同步失败天然降级,无需状态机 |
| API 风格 | REST + WebSocket | gRPC | **REST + WS** | 浏览器原生支持 |
| API 版本化 | URL 前缀 `/v1/` | Header | **URL 前缀** | 显式、可缓存 |
| Qt WS 库 | `QWebSocket` | `QtWebSockets` | **`QWebSocket`** | Qt6 原生 |
| Vue WS 库 | 原生 `WebSocket` | `socket.io-client` | **原生** | 后端 Spring WS,socket.io 不兼容 |

---

## 5. 数据模型

### 5.1 领域对象 (简化版,3 个核心对象)

```
┌─────────────────────────────────────────────────────────────┐
│  PlaySyncState (值对象,Qt/Vue/Java 共享结构)                  │
│  ─────────────────────────────────────────────────────────  │
│  • userId: Long                                             │
│  • musicId: Long                                            │
│  • musicName / artist / coverUrl: String   (冗余,减少联查)   │
│  • positionMs / durationMs: Long                            │
│  • isPlaying: Boolean                                       │
│  • playMode: String  ("order"|"loop"|"random")              │
│  • deviceId / deviceName: String                            │
│  • version: Long            (LWW 版本号,MySQL 自增)         │
│  • updatedAt: Long          (epoch ms)                      │
└─────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────┐
│  Device (实体)                                               │
│  ─────────────────────────────────────────────────────────  │
│  • userId / deviceId: String                                │
│  • deviceName: String                                       │
│  • platform: String  ("web"|"qt"|"mini")                    │
│  • isOnline: Boolean        (WS 连接状态)                    │
│  • lastSeenAt: Long         (最后心跳时间)                   │
└─────────────────────────────────────────────────────────────┘

┌─────────────────────────────────────────────────────────────┐
│  PlaySyncService (服务)                                      │
│  ─────────────────────────────────────────────────────────  │
│  • push(cmd) → PushResult                                   │
│  • poll(userId) → PlaySyncStateVO                           │
│  • resume(userId, excludeDeviceId) → PlaySyncStateVO        │
│  • listDevices(userId) → List<DeviceVO>                     │
│  ★ v0.3 已删除: ack(userId, deviceId, version)               │
└─────────────────────────────────────────────────────────────┘
```

> 不再使用 Aggregate Root / Value Object / Command / Strategy / Decision 等 DDD 重型抽象。同步模块语义简单,3 个对象足够。

### 5.2 ER 图

```
┌─────────────────────┐        ┌─────────────────────────┐
│ user (现有)         │        │ user_sync_config (现有)  │
│ ─────────────────── │        │ ─────────────────────── │
│ id (PK)             │ 1───1  │ id (PK)                 │
│ username            │◄───────│ user_id (UK)            │
│ ...                 │        │ sync_enabled            │
└─────────┬───────────┘        │ sync_playlist           │
          │                    │ sync_likes              │
          │ 1───1               │ sync_history            │
          │                    │ sync_progress           │
          ├────────────────────►│ sync_preferences        │
          │                    │ update_time             │
          │                    └─────────────────────────┘
          │
          │ 1───1               ┌─────────────────────────────┐
          ├────────────────────►│ user_play_state (新增)       │  ← 事实来源
          │                    │ ─────────────────────────── │
          │                    │ user_id (PK)                │
          │                    │ music_id                    │
          │                    │ music_name (冗余)           │
          │                    │ artist (冗余)               │
          │                    │ cover_url (冗余)            │
          │                    │ position_ms                 │
          │                    │ duration_ms                 │
          │                    │ is_playing                  │
          │                    │ play_mode                   │
          │                    │ device_id                   │
          │                    │ device_name                 │
          │                    │ version (LWW)               │
          │                    │ updated_at (毫秒)           │
          │                    └─────────────────────────────┘
          │
          │ 1───*               ┌─────────────────────────────┐
          ├────────────────────►│ user_device (新增)           │
          │                    │ ─────────────────────────── │
          │                    │ id (PK)                     │
          │                    │ user_id                     │
          │                    │ device_id (UK per user)     │
          │                    │ device_name                 │
          │                    │ platform                    │
          │                    │ is_online (WS 状态)         │
          │                    │ last_seen_at (毫秒)         │
          │                    │ created_at                  │
          │                    └─────────────────────────────┘
          │
          │ 1───*               ┌─────────────────────────┐
          └────────────────────►│ user_history (现有)      │
                               │ ─────────────────────── │
                               │ id (PK)                 │
                               │ user_id (FK)            │
                               │ music_id (FK)           │
                               │ play_time               │
                               │ play_count              │
                               │ + position_ms (新增)    │  ← 跨端续播归档
                               │ + duration_ms (新增)    │
                               │ + device_id (新增)      │
                               └─────────────────────────┘
```

### 5.3 表结构 DDL

```sql
-- ============================================================
-- 1. user_play_state: 用户播放状态 (事实来源,新增)
--    ★ 一人一条:PRIMARY KEY(user_id) 保证一个用户永远只有 1 行最新状态
--    ★ 历史状态归档到 user_history,本表只反映"当下"
-- ============================================================
CREATE TABLE `user_play_state` (
  `user_id`       BIGINT       NOT NULL COMMENT '用户 ID (主键,一人一条)',
  `music_id`      BIGINT       NOT NULL COMMENT '当前播放歌曲 ID',
  `music_name`    VARCHAR(255) NOT NULL DEFAULT '' COMMENT '歌曲名(冗余,避免联查)',
  `artist`        VARCHAR(255) NOT NULL DEFAULT '' COMMENT '歌手(冗余)',
  `cover_url`     VARCHAR(512) NOT NULL DEFAULT '' COMMENT '封面 URL(冗余)',
  `position_ms`   BIGINT       NOT NULL DEFAULT 0 COMMENT '播放位置(毫秒)',
  `duration_ms`   BIGINT       NOT NULL DEFAULT 0 COMMENT '总时长(毫秒)',
  `is_playing`    TINYINT(1)   NOT NULL DEFAULT 0 COMMENT '1=播放中 0=暂停',
  `play_mode`     VARCHAR(16)  NOT NULL DEFAULT 'order' COMMENT 'order|loop|random',
  `device_id`     VARCHAR(64)  NOT NULL DEFAULT '' COMMENT '最后活跃设备 ID',
  `device_name`   VARCHAR(128) NOT NULL DEFAULT '' COMMENT '最后活跃设备名',
  `version`       BIGINT       NOT NULL DEFAULT 0 COMMENT 'LWW 版本号(乐观锁,每次 UPDATE +1)',
  `updated_at`    DATETIME(3)  NOT NULL DEFAULT CURRENT_TIMESTAMP(3) ON UPDATE CURRENT_TIMESTAMP(3),
  PRIMARY KEY (`user_id`),   -- ★ 一人一条硬约束
  KEY `idx_updated_at` (`updated_at`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='用户播放状态(事实来源,一人一条)';

-- ============================================================
-- 2. user_device: 用户设备表 (新增)
-- ============================================================
CREATE TABLE `user_device` (
  `id`            BIGINT       NOT NULL AUTO_INCREMENT,
  `user_id`       BIGINT       NOT NULL,
  `device_id`     VARCHAR(64)  NOT NULL COMMENT '客户端生成 UUID 持久化',
  `device_name`   VARCHAR(128) NOT NULL COMMENT '显示名(如 Chrome-Windows)',
  `platform`      VARCHAR(16)  NOT NULL COMMENT 'web|qt|mini',
  `is_online`     TINYINT(1)   NOT NULL DEFAULT 0 COMMENT 'WS 连接状态',
  `last_seen_at`  DATETIME(3)  NOT NULL COMMENT '最后心跳时间',
  `created_at`    DATETIME     NOT NULL DEFAULT CURRENT_TIMESTAMP,
  PRIMARY KEY (`id`),
  UNIQUE KEY `uk_user_device` (`user_id`, `device_id`),
  KEY `idx_user_online` (`user_id`, `is_online`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COMMENT='用户设备表';

-- ============================================================
-- 3. user_history: 播放历史表 (扩展现有)
-- ============================================================
ALTER TABLE `user_history`
  ADD COLUMN `position_ms`  BIGINT DEFAULT 0 COMMENT '最后播放位置' AFTER `play_count`,
  ADD COLUMN `duration_ms`  BIGINT DEFAULT 0 COMMENT '歌曲时长' AFTER `position_ms`,
  ADD COLUMN `device_id`    VARCHAR(64) DEFAULT NULL COMMENT '播放来源设备' AFTER `duration_ms`,
  ADD INDEX `idx_user_play_time` (`user_id`, `play_time`);
```

**关键设计点**:
- **`user_play_state` 主键即 `user_id`,一人一条最新状态** (硬约束):
  - 任意时刻,一个用户在 `user_play_state` 表中**最多只有 1 行**。
  - push 时用 `INSERT ... ON DUPLICATE KEY UPDATE`(或先 SELECT 后 INSERT/UPDATE),绝不允许多条历史状态共存。
  - 这是 `resume` 接口语义清晰的前提: "拉取其他设备的最新状态" = "拉取这一行(若 activeDeviceId != 我自己)"。
  - 历史状态归档到 `user_history` 表(切歌时归档),`user_play_state` 永远只反映"当下"。
- `music_name`/`artist`/`cover_url` 冗余存储,避免每次 poll 都联查 `music` 表;接受短暂不一致(用户切歌时同步更新)。
- `version` 字段配合乐观锁,LWW 仲裁一行 SQL 解决。
- `updated_at` 用 `DATETIME(3)` (毫秒精度),用于辅助 LWW 判断。
- `user_device.is_online` 由 WS 连接建立/关闭时 UPDATE;**心跳节流**见 §7.3,避免每 30s 一次 heartbeat 都落库。

### 5.4 Redis 缓存规范 (可插拔,默认关闭)

> **核心变更 (v0.3)**: Redis 从"默认组件"改为"**可插拔组件**"。
> - 单机/小用户量部署:**无需启动 Redis**,业务零感知。
> - 用户量增长到 10 万级别:配置 `play-sync.cache.enabled=true` 即可启用,业务代码无需改动。

#### 5.4.1 PlaySyncCache 抽象接口

```java
package com.soniccoveradio.core.cache;

public interface PlaySyncCache {
    /** 读取缓存 (命中返回 VO,未命中返回 null) */
    PlaySyncStateVO get(Long userId);

    /** 写入缓存 (带 TTL) */
    void put(Long userId, PlaySyncStateVO vo);

    /** 失效缓存 (push 时调用) */
    void evict(Long userId);
}
```

#### 5.4.2 两种实现 (Spring 根据配置自动注入)

```java
/** 默认实现: 无操作 (单机/小用户量,无需 Redis) */
@Component
@ConditionalOnProperty(name = "vibemusic.play-sync.cache.enabled", havingValue = "false", matchIfMissing = true)
public class NoOpPlaySyncCache implements PlaySyncCache {
    @Override public PlaySyncStateVO get(Long userId) { return null; }
    @Override public void put(Long userId, PlaySyncStateVO vo) { /* no-op */ }
    @Override public void evict(Long userId) { /* no-op */ }
}

/** 可插拔实现: Redis 缓存 (10 万用户级别启用) */
@Component
@ConditionalOnProperty(name = "vibemusic.play-sync.cache.enabled", havingValue = "true")
@RequiredArgsConstructor
public class RedisPlaySyncCache implements PlaySyncCache {

    private final RedisTemplate<String, Object> redisTemplate;
    private static final String KEY_PREFIX = "playsync:";
    private static final long TTL_SECONDS = 30;

    @Override
    public PlaySyncStateVO get(Long userId) {
        try {
            Object cached = redisTemplate.opsForValue().get(KEY_PREFIX + userId);
            return cached instanceof PlaySyncStateVO ? (PlaySyncStateVO) cached : null;
        } catch (Exception e) {
            log.warn("[PlaySyncCache] Redis get failed, fallback to MySQL: {}", e.getMessage());
            return null;  // Redis 异常时静默降级到 MySQL
        }
    }

    @Override
    public void put(Long userId, PlaySyncStateVO vo) {
        try {
            redisTemplate.opsForValue().set(KEY_PREFIX + userId, vo, TTL_SECONDS, TimeUnit.SECONDS);
        } catch (Exception e) {
            log.warn("[PlaySyncCache] Redis put failed: {}", e.getMessage());
        }
    }

    @Override
    public void evict(Long userId) {
        try {
            redisTemplate.delete(KEY_PREFIX + userId);
        } catch (Exception e) {
            log.warn("[PlaySyncCache] Redis evict failed: {}", e.getMessage());
        }
    }
}
```

#### 5.4.3 Redis Key 规范 (仅 RedisCache 实现时存在)

| Key 模式 | 类型 | TTL | 用途 |
|---|---|---|---|
| `playsync:{userId}` | String (JSON) | 30s | **仅缓存 poll 结果**;push 时主动 `DEL` 失效 |

**只有这 1 种 Key**(且仅在 `cache.enabled=true` 时存在)。NoOpCache 实现下完全不访问 Redis。

#### 5.4.4 缓存策略

- `poll` 路径: `cache.get(uid)` → 命中返回;未命中查 MySQL,`cache.put(uid, vo)` 回填。
- `push` 路径: UPDATE MySQL 后 `cache.evict(uid)` 失效,保证下次 poll 拿到最新数据。
- `resume` / `devices` 不走缓存(实时性要求高,直接查 MySQL)。
- **Redis 异常时静默降级**: `get` 返回 null 触发回源 MySQL;`put`/`evict` 失败仅记 warn 日志,不影响主路径。

### 5.5 数据生命周期

```
[实时状态]                          [归档]
user_play_state  ──切歌时──►  user_history
   (MySQL,永久)                  (MySQL,保留 90 天)
      │
      │ poll 时缓存 30s
      ▼
   Redis
   playsync:{uid}
   (TTL 30s, push 时失效)
```

---

## 6. API 设计 (v1)

### 6.1 强类型 DTO/VO

```java
// ==================== DTO (入参) ====================

@Data
public class PushStateDTO {
    @NotNull private Long musicId;
    @NotNull @Min(0) private Long positionMs;
    @Min(0) private Long durationMs;
    private Boolean isPlaying;
    @Pattern(regexp = "order|loop|random") private String playMode;
    @NotBlank private String deviceId;
    private String deviceName;
    private String musicName;      // 冗余字段,减少后端联查
    private String artist;
    private String coverUrl;
    @NotNull private Long clientTimestamp;  // 客户端时间戳 (ms),辅助 LWW
}

// ==================== VO (出参) ====================

@Data
@Builder
public class PlaySyncStateVO {
    private Long musicId;
    private String name;
    private String artist;
    private String coverUrl;
    private Long positionMs;
    private Long durationMs;
    private Boolean isPlaying;
    private String playMode;
    private String activeDeviceId;
    private String activeDeviceName;
    private Long version;            // MySQL 当前版本号
    private Long updatedAt;          // MySQL updated_at (ms)
}

@Data @Builder
public class DeviceVO {
    private String deviceId;
    private String deviceName;
    private String platform;         // web / qt / mini
    private Boolean isOnline;
    private Long lastSeenAt;         // ms
    private Boolean isCurrent;       // 是否为当前请求设备
}

@Data @Builder
public class PushResult {
    private Boolean accepted;
    private Long version;            // 服务端最新版本号
    private String rejectReason;     // rejected 时填
}
```

### 6.2 REST 接口契约

| 方法 | 路径 | 入参 | 出参 | 用途 |
|---|---|---|---|---|
| POST | `/v1/sync/push` | `PushStateDTO` (body) + JWT | `Result<PushResult>` | 上报状态 |
| GET | `/v1/sync/poll` | JWT | `Result<PlaySyncStateVO>` | 拉取当前快照(可走缓存,见 §5.4) |
| GET | `/v1/sync/resume` | JWT + `X-Device-Id` 头 | `Result<PlaySyncStateVO>` | 续播: 排除当前设备 |
| GET | `/v1/sync/devices` | JWT | `Result<List<DeviceVO>>` | 设备列表 |
| GET | `/v1/sync/config` | JWT | `Result<SyncConfigVO>` | 同步开关 (现有) |
| PUT | `/v1/sync/config` | `SyncConfigDTO` + JWT | `Result<Void>` | 更新开关 (现有) |

**通用约定**:
- 响应包裹在 `Result<T> { code, msg, data }`,code=200 成功。
- 请求需 `Authorization: Bearer <jwt>` + `Terminal-Type: web|qt|mini` + `X-Device-Id: <uuid>` 头。
- 时间戳统一毫秒 (epoch millis)。

### 6.3 WebSocket 协议

#### 6.3.1 握手

```
URL: ws://host/ws/sync?token=<jwt>&deviceId=<uuid>&deviceName=<enc>&platform=web|qt|mini
```

- 握手通过 query string 传 JWT(浏览器原生 WS 不支持自定义头)。
- 服务端 `WebSocketInterceptor` 校验 JWT,失败返回 401 关闭。
- Qt 端可用 `QNetworkRequest` 设置 `Authorization` 头。

#### 6.3.2 消息格式 (JSON)

```json
// ① 服务端 → 客户端: 状态变更通知
{
  "type": "state_changed",
  "data": { /* PlaySyncStateVO */ }
}

// ② 服务端 → 客户端: 设备列表变更
{
  "type": "device_list_changed",
  "data": [ /* DeviceVO[] */ ]
}

// ③ 客户端 → 服务端: 心跳 (30s 一次)
{ "type": "heartbeat", "ts": 1789123456789 }

// ④ 服务端 → 客户端: 心跳 ACK
{ "type": "heartbeat_ack", "ts": 1789123456789 }

// ⑤ 服务端 → 客户端: 错误
{ "type": "error", "code": "AUTH_EXPIRED", "msg": "JWT 已过期" }
```

> **v0.3 删除**: 原 `state_ack` 消息类型已删除。状态同步非 MQ/订单/支付,5s 后下一次 push 即覆盖,ACK 无业务价值。

#### 6.3.3 心跳与超时

| 方向 | 间隔 | 超时处理 |
|---|---|---|
| 客户端 → 服务端 heartbeat | 30s | 服务端 60s 未收到 → 主动关闭,UPDATE `user_device.is_online=0` |
| 服务端 → 客户端 heartbeat_ack | 即时响应 | 客户端 60s 未收到 ack → 触发重连 |
| 重连退避 | 指数退避 + jitter: `1s, 2s, 4s, 8s, 16s, 30s (cap)` | 避免雪崩 |

### 6.4 错误码

| HTTP | code (业务) | 含义 | 客户端处理 |
|---|---|---|---|
| 200 | 200 | 成功 | — |
| 400 | 40001 | 参数校验失败 | 静默丢弃,记录日志 |
| 401 | 40101 | JWT 无效/过期 | 触发 refresh,失败则跳登录 |
| 409 | 40901 | LWW 拒绝 (version 过旧) | 静默丢弃 (pushRejected 信号) |
| 429 | 42901 | 限流 (单用户 > 10 QPS) | 退避 1s 重试 |
| 500 | 50001 | 服务端内部错误 | 重试 1 次后降级 |
| 503 | 50301 | MySQL 不可达 | 降级到本地播放,告警 |

### 6.5 LWW 仲裁 (一行 SQL)

**乐观锁 SQL**:

```sql
-- 只有当客户端时间戳 > 服务端 updated_at - 5s 容忍度时,才接受写入
UPDATE user_play_state
SET music_id = ?, position_ms = ?, duration_ms = ?, is_playing = ?, play_mode = ?,
    device_id = ?, device_name = ?, music_name = ?, artist = ?, cover_url = ?,
    version = version + 1, updated_at = NOW(3)
WHERE user_id = ?
  AND (? > DATE_SUB(updated_at, INTERVAL 5 SECOND) OR version = 0)
```

或者更简单(只用 version 字段):

```java
public PushResult push(PushStateDTO dto, Long userId) {
    UserPlayStateEntity current = repo.selectById(userId);
    if (current == null) {
        // 首次写入
        repo.insert(toEntity(dto, userId));
        return PushResult.accepted(1L);
    }
    // LWW: 客户端时间戳落后服务端 5s 以上 → 拒绝
    if (dto.getClientTimestamp() < current.getUpdatedAt().getTime() - 5000) {
        return PushResult.rejected("stale_state");
    }
    int rows = repo.updateByIdWithVersion(toEntity(dto, userId), current.getVersion());
    if (rows == 0) {
        return PushResult.rejected("version_conflict");  // 并发冲突,客户端重新 poll
    }
    return PushResult.accepted(current.getVersion() + 1);
}
```

```xml
<!-- Mapper.xml: 乐观锁 UPDATE -->
<update id="updateByIdWithVersion">
  UPDATE user_play_state
  SET music_id=#{musicId}, position_ms=#{positionMs}, duration_ms=#{durationMs},
      is_playing=#{isPlaying}, play_mode=#{playMode},
      device_id=#{deviceId}, device_name=#{deviceName},
      music_name=#{musicName}, artist=#{artist}, cover_url=#{coverUrl},
      version = version + 1, updated_at = NOW(3)
  WHERE user_id = #{userId} AND version = #{expectedVersion}
</update>
```

**幂等性**: 客户端可在请求头携带 `X-Req-Id`(UUID)用于追踪重试,**本期不强制实现去重**——网络重试概率低,LWW 已能处理重复写入(同一首歌的重复 push 会被 `version` 乐观锁自然兜底)。若未来需要严格去重,可在启用 Redis 后用 `SETNX reqid:{userId}:{reqId}` (TTL 1min) 实现,**业务层不变**。

---

## 7. 后端实现规范

### 7.1 分层架构 (硬约束)

```
controller/common/PlaySyncController.java        ← HTTP 入口
controller/common/PlaySyncWSHandler.java         ← WS 入口
        │
        ▼
service/playsync/PlaySyncService.java            ← 接口
service/impl/playsync/PlaySyncServiceImpl.java   ← 实现 (业务编排)
        │
        ├──► mapper/business/UserPlayStateMapper.java   ← MySQL (事实来源)
        ├──► mapper/business/UserDeviceMapper.java      ← MySQL
        ├──► core/cache/PlaySyncCache.java              ← 缓存抽象 (可插拔)
        │       ├── NoOpPlaySyncCache      (默认,无操作)
        │       └── RedisPlaySyncCache     (@ConditionalOnProperty cache.enabled=true)
        └──► core/websocket/WebSocketManager.java       ← 内存广播
```

> **硬约束**:
> 1. `PlaySyncServiceImpl` 依赖 `PlaySyncCache` **接口**,不直接持有 `RedisTemplate`。Spring 根据 `play-sync.cache.enabled` 配置自动注入 `NoOpPlaySyncCache`(默认)或 `RedisPlaySyncCache`(可插拔)。
> 2. `PlaySyncServiceImpl` 直接持有 Mapper (MyBatis-Plus) 和 `WebSocketManager`,**不再**通过 Facade 间接。同步模块简单,无需 Facade 层。
> 3. `WebSocketManager` 是纯内存组件,无外部依赖,负责同用户多 session 广播。
> 4. DTO/VO/Entity 完全隔离,禁止 Entity 透传到 Controller。
> 5. 一个 Service 不承载多领域逻辑,`PlaySyncService` 只管同步状态,`SyncConfigService` 只管开关。
> 6. `user_play_state` 表一人一条 (PRIMARY KEY=user_id),push 时用 `INSERT ... ON DUPLICATE KEY UPDATE` 或 SELECT+UPDATE,绝不允许多条。

### 7.2 PlaySyncService 核心实现

```java
@Slf4j
@Service
@RequiredArgsConstructor
public class PlaySyncServiceImpl implements PlaySyncService {

    private final UserPlayStateMapper playStateMapper;
    private final UserDeviceMapper deviceMapper;
    private final WebSocketManager wsManager;
    private final PlaySyncCache cache;  // ★ 接口注入: NoOpCache (默认) 或 RedisCache (可插拔)

    @Override
    @Timed(value = "sync_push_duration", percentiles = {0.5, 0.95, 0.99})
    public PushResult push(PushStateDTO dto, Long userId) {
        // 1. 查当前状态 (一人一条,PRIMARY KEY=user_id)
        UserPlayStateEntity current = playStateMapper.selectById(userId);

        // 2. 首次写入
        if (current == null) {
            UserPlayStateEntity entity = toEntity(dto, userId);
            entity.setVersion(1L);
            playStateMapper.insert(entity);
            afterPushSuccess(userId, entity);
            return PushResult.accepted(1L);
        }

        // 3. LWW 仲裁: 客户端时间戳落后服务端 5s 以上 → 拒绝
        long serverTs = current.getUpdatedAt().toInstant(ZoneOffset.UTC).toEpochMilli();
        if (dto.getClientTimestamp() < serverTs - 5000) {
            log.debug("[PlaySync] stale push rejected: uid={}, clientTs={}, serverTs={}",
                userId, dto.getClientTimestamp(), serverTs);
            return PushResult.rejected("stale_state");
        }

        // 4. 乐观锁 UPDATE (一人一条,WHERE user_id=? AND version=?)
        int rows = playStateMapper.updateByIdWithVersion(toEntity(dto, userId), current.getVersion());
        if (rows == 0) {
            log.debug("[PlaySync] version conflict: uid={}, version={}", userId, current.getVersion());
            return PushResult.rejected("version_conflict");
        }

        // 5. 失效缓存 + WS 广播
        UserPlayStateEntity updated = playStateMapper.selectById(userId);
        afterPushSuccess(userId, updated);
        return PushResult.accepted(updated.getVersion());
    }

    private void afterPushSuccess(Long userId, UserPlayStateEntity entity) {
        // 失效缓存 (NoOpCache 时为空操作,RedisCache 时 DEL)
        cache.evict(userId);

        // WS 广播给同用户其他 session
        PlaySyncStateVO vo = toVO(entity);
        wsManager.broadcast(userId, vo);

        // 设备心跳 (节流: 30s 一次,见 §7.3 WebSocketManager.heartbeat)
        wsManager.heartbeatIfNeeded(userId, entity.getDeviceId(), entity.getDeviceName());
    }

    @Override
    public PlaySyncStateVO poll(Long userId) {
        // 1. 查缓存 (NoOpCache 永远返回 null,直接回源 MySQL)
        PlaySyncStateVO cached = cache.get(userId);
        if (cached != null) {
            return cached;
        }

        // 2. 回源 MySQL (一人一条,PRIMARY KEY 查询)
        UserPlayStateEntity entity = playStateMapper.selectById(userId);
        if (entity == null) {
            return PlaySyncStateVO.empty();
        }
        PlaySyncStateVO vo = toVO(entity);

        // 3. 回填缓存 (NoOpCache 时空操作)
        cache.put(userId, vo);
        return vo;
    }

    @Override
    public PlaySyncStateVO resume(Long userId, String excludeDeviceId) {
        UserPlayStateEntity entity = playStateMapper.selectById(userId);
        if (entity == null) return PlaySyncStateVO.empty();
        // 当前设备就是最后活跃设备 → 返回空(没有其他设备的状态可续播)
        // ★ 因 user_play_state 一人一条,这里语义极其清晰
        if (excludeDeviceId.equals(entity.getDeviceId())) {
            return PlaySyncStateVO.empty();
        }
        return toVO(entity);
    }

    @Override
    public List<DeviceVO> listDevices(Long userId) {
        return deviceMapper.selectByUserId(userId).stream()
            .map(e -> toDeviceVO(e, userId))
            .collect(Collectors.toList());
    }

    // ★ v0.3 删除: ack(userId, deviceId, version) 方法已移除
}
```

### 7.3 WebSocketManager (单机内存广播 + 心跳节流)

> **v0.3 关键改进**: 设备心跳 UPDATE 节流,避免每个 30s heartbeat 都打 MySQL。
> - 内存维护 `lastSeenAt` 时间戳。
> - 仅当距上次落库 ≥ 30s 时,才 UPDATE `user_device.last_seen_at`。
> - WS 连接建立/关闭时**必定** UPDATE `is_online` 字段(这两个事件低频,无需节流)。

```java
@Slf4j
@Component
@RequiredArgsConstructor
public class WebSocketManager {

    private final UserDeviceMapper deviceMapper;
    private final ObjectMapper objectMapper;

    /** userId → Set<WebSocketSession> (并发安全) */
    private final ConcurrentHashMap<Long, Set<WebSocketSession>> userSessions = new ConcurrentHashMap<>();

    /** (userId, deviceId) → 内存中的最后心跳落库时间 (节流用) */
    private final ConcurrentHashMap<String, Long> lastHeartbeatFlush = new ConcurrentHashMap<>();

    /** 心跳节流阈值: 30s 内多次心跳只落库一次 */
    private static final long HEARTBEAT_FLUSH_INTERVAL_MS = 30_000L;

    /** 注册 WS session (连接建立时调用) — 必定 UPDATE is_online=1 */
    public void register(Long userId, String deviceId, String deviceName, WebSocketSession session) {
        userSessions.computeIfAbsent(userId, k -> ConcurrentHashMap.newKeySet()).add(session);
        // 连接建立: 直接落库 (低频事件,无需节流)
        long now = System.currentTimeMillis();
        deviceMapper.upsertOnline(userId, deviceId, deviceName, true, now);
        lastHeartbeatFlush.put(deviceKey(userId, deviceId), now);
        log.info("[WS] registered: uid={}, deviceId={}, total sessions={}",
            userId, deviceId, userSessions.get(userId).size());
        broadcastDeviceList(userId);
    }

    /** 注销 WS session (连接关闭时调用) — 必定 UPDATE is_online=0 */
    public void unregister(Long userId, String deviceId, WebSocketSession session) {
        Set<WebSocketSession> sessions = userSessions.get(userId);
        if (sessions != null) {
            sessions.remove(session);
            if (sessions.isEmpty()) {
                userSessions.remove(userId);
                // 连接关闭: 直接落库 (低频事件,无需节流)
                deviceMapper.updateOnlineStatus(userId, deviceId, false, System.currentTimeMillis());
                lastHeartbeatFlush.remove(deviceKey(userId, deviceId));
            }
        }
        log.info("[WS] unregistered: uid={}, deviceId={}", userId, deviceId);
        broadcastDeviceList(userId);
    }

    /** 心跳节流: 仅当距上次落库 ≥ 30s 时才 UPDATE */
    public void heartbeatIfNeeded(Long userId, String deviceId, String deviceName) {
        String key = deviceKey(userId, deviceId);
        long now = System.currentTimeMillis();
        Long lastFlush = lastHeartbeatFlush.get(key);
        if (lastFlush != null && (now - lastFlush) < HEARTBEAT_FLUSH_INTERVAL_MS) {
            return;  // 30s 内已落库,跳过
        }
        deviceMapper.updateLastSeen(userId, deviceId, now);
        lastHeartbeatFlush.put(key, now);
    }

    /** 广播状态变更给同用户所有 session */
    public void broadcast(Long userId, PlaySyncStateVO state) {
        Set<WebSocketSession> sessions = userSessions.get(userId);
        if (sessions == null || sessions.isEmpty()) return;

        String message;
        try {
            message = objectMapper.writeValueAsString(Map.of(
                "type", "state_changed",
                "data", state
            ));
        } catch (JsonProcessingException e) {
            log.error("[WS] serialize failed", e);
            return;
        }

        for (WebSocketSession s : sessions) {
            if (s.isOpen()) {
                try {
                    s.sendMessage(new TextMessage(message));
                } catch (IOException e) {
                    log.warn("[WS] send failed: {}", e.getMessage());
                }
            }
        }
    }

    /** 广播设备列表变更 */
    public void broadcastDeviceList(Long userId) {
        // 查询用户所有设备,推送给所有 session
        // ... (省略实现,与 broadcast 类似)
    }

    public int totalConnections() {
        return userSessions.values().stream().mapToInt(Set::size).sum();
    }

    private static String deviceKey(Long userId, String deviceId) {
        return userId + ":" + deviceId;
    }
}
```

**心跳节流收益**:
- 1k 在线用户,30s heartbeat 一次 → 不节流时 33 UPDATE/s。
- 节流后(30s 内多次心跳只 UPDATE 一次)→ 33 UPDATE/s(因 heartbeat 本身就是 30s 间隔)。
- **真正收益场景**: push 触发的 `heartbeatIfNeeded`(5s 节流 push 频率) → 不节流时 200 UPDATE/s,节流后仅 33 UPDATE/s,**降低 83% 写入**。

### 7.4 PlaySyncWSHandler

```java
@Slf4j
@Component
@RequiredArgsConstructor
public class PlaySyncWSHandler extends TextWebSocketHandler {

    private final WebSocketManager wsManager;
    private final PlaySyncService playSyncService;
    private final ObjectMapper objectMapper;

    @Override
    public void afterConnectionEstablished(WebSocketSession session) {
        Long userId = (Long) session.getAttributes().get("userId");
        String deviceId = (String) session.getAttributes().get("deviceId");
        String deviceName = (String) session.getAttributes().get("deviceName");
        wsManager.register(userId, deviceId, deviceName, session);
    }

    @Override
    protected void handleTextMessage(WebSocketSession session, TextMessage message) throws IOException {
        JsonNode node = objectMapper.readTree(message.getPayload());
        String type = node.get("type").asText();
        Long userId = (Long) session.getAttributes().get("userId");
        String deviceId = (String) session.getAttributes().get("deviceId");

        switch (type) {
            case "heartbeat" -> {
                // 心跳: 节流落库 + 回复 ack
                wsManager.heartbeatIfNeeded(userId, deviceId,
                    (String) session.getAttributes().get("deviceName"));
                session.sendMessage(new TextMessage(
                    objectMapper.writeValueAsString(Map.of("type", "heartbeat_ack", "ts", node.get("ts").asLong()))
                ));
            }
            // ★ v0.3 删除: "state_ack" 分支已移除 (状态同步非 MQ,无业务价值)
            default -> log.warn("[WS] unknown message type: {}", type);
        }
    }

    @Override
    public void afterConnectionClosed(WebSocketSession session, CloseStatus status) {
        Long userId = (Long) session.getAttributes().get("userId");
        String deviceId = (String) session.getAttributes().get("deviceId");
        wsManager.unregister(userId, deviceId, session);
    }
}
```

### 7.5 WebSocketInterceptor (JWT 校验)

```java
@Component
@RequiredArgsConstructor
public class PlaySyncWSInterceptor implements HandshakeInterceptor {

    private final JwtUtil jwtUtil;

    @Override
    public boolean beforeHandshake(ServerHttpRequest request, ServerHttpResponse response,
                                   WebSocketHandler wsHandler, Map<String, Object> attributes) {
        // 从 query string 提取 token / deviceId / platform
        URI uri = request.getURI();
        String query = uri.getQuery();
        Map<String, String> params = parseQuery(query);

        String token = params.get("token");
        String deviceId = params.get("deviceId");
        String platform = params.get("platform");
        String deviceName = params.getOrDefault("deviceName", platform + "-device");

        if (token == null || !jwtUtil.validate(token)) {
            response.setStatusCode(HttpStatus.UNAUTHORIZED);
            return false;
        }
        Long userId = jwtUtil.getUserId(token);
        if (userId == null) {
            response.setStatusCode(HttpStatus.UNAUTHORIZED);
            return false;
        }

        attributes.put("userId", userId);
        attributes.put("deviceId", deviceId);
        attributes.put("platform", platform);
        attributes.put("deviceName", URLDecoder.decode(deviceName, StandardCharsets.UTF_8));
        return true;
    }

    @Override
    public void afterHandshake(ServerHttpRequest request, ServerHttpResponse response,
                               WebSocketHandler wsHandler, Exception exception) {
    }
}
```

### 7.6 线程池配置

| 线程池 | core | max | queue | 拒绝策略 | 用途 |
|---|---|---|---|---|---|
| tomcat (现有) | 200 | 200 | 100 | Abort | HTTP 请求 |
| syncWsExecutor (新增) | 4 | 8 | 1000 | CallerRuns | WS 广播(避免阻塞推送线程) |
| HikariCP (现有) | 20 | 20 | — | — | MySQL |

```java
@Configuration
public class SyncAsyncConfig {

    /** WS 广播线程池 (避免阻塞业务线程) */
    @Bean("syncWsExecutor")
    public ThreadPoolTaskExecutor syncWsExecutor() {
        ThreadPoolTaskExecutor exec = new ThreadPoolTaskExecutor();
        exec.setCorePoolSize(4);
        exec.setMaxPoolSize(8);
        exec.setQueueCapacity(1000);
        exec.setThreadNamePrefix("sync-ws-");
        exec.initialize();
        return exec;
    }
}
```

> 不再需要 `syncArchiveExecutor` (无异步归档,MySQL 即时写入)。不再需要 `syncPushExecutor` (单机直连无需 Redis 订阅线程)。

---

## 8. Qt 客户端实现规范

### 8.1 命名空间与目录

```
client-qt-desktop/src/
├── service/sync/
│   ├── SyncClient.h/.cpp              ← 已存在,需重构 (REST + WS 双通道)
│   ├── SyncMessageCodec.h/.cpp        ← 新增: WS 消息 ↔ PlaySyncState 编解码
│   └── SyncOfflineQueue.h/.cpp        ← 新增: 离线队列 (QQueue + QSettings 持久化)
├── application/
│   ├── SyncCoordinator.h/.cpp         ← 已存在,需重构 (续播交互 + 平滑 seek)
│   └── ApplicationContext.h/.cpp      ← 已存在,注入点
├── domain/
│   └── PlaySyncState.h                ← 新增: 领域模型
└── ui/sync/
    ├── ContinuePlaybackDialog.h/.cpp  ← 新增: "继续播放"弹窗
    └── DeviceListWidget.h/.cpp        ← 新增: 设备列表入口
```

**命名空间**: 所有同步代码统一在 `namespace sc::sync { ... }` 内,避免污染全局。

> 删除 v0.1 中的 `SyncConnectionFSM` (用枚举即可,无需状态机类) 和 `SyncCircuitBreaker` (天然降级,无需熔断器)。

### 8.2 PlaySyncState 领域模型

```cpp
// domain/PlaySyncState.h
#pragma once
#include <QString>
#include <QJsonObject>

namespace sc::sync {

enum class SyncSource { Push, Poll, WebSocket };

enum class ConnectionState { Disconnected, Connecting, Connected, Reconnecting };

struct PlaySyncState {
    qint64 userId = 0;
    qint64 musicId = 0;
    QString name;
    QString artist;
    QString coverUrl;
    qint64 positionMs = 0;
    qint64 durationMs = 0;
    bool isPlaying = false;
    QString playMode;          // "order" | "loop" | "random"
    QString activeDeviceId;
    QString activeDeviceName;
    qint64 version = 0;
    qint64 updatedAt = 0;

    bool isNull() const { return musicId == 0; }

    static PlaySyncState fromJson(const QJsonObject& obj);
    QJsonObject toJson() const;
};

struct DeviceVO {
    QString deviceId;
    QString deviceName;
    QString platform;          // "web" | "qt" | "mini"
    bool isOnline = false;
    qint64 lastSeenAt = 0;
    bool isCurrent = false;

    static DeviceVO fromJson(const QJsonObject& obj);
};

} // namespace sc::sync
```

### 8.3 SyncClient 重构

```cpp
#pragma once
#include <QObject>
#include <QTimer>
#include <QWebSocket>
#include <QSettings>
#include <QMutex>
#include <QPointer>
#include "domain/PlaySyncState.h"

class HttpClient;

namespace sc::sync {

class SyncOfflineQueue;

class SyncClient : public QObject {
    Q_OBJECT
public:
    explicit SyncClient(QObject* parent = nullptr);
    ~SyncClient() override;

    void setHttpClient(HttpClient* http);
    void setWebSocketUrl(const QUrl& url);

    // ===== 生命周期 =====
    void start();   // 启动 polling + WS 连接
    void stop();

    // ===== 状态上报 =====
    void pushState(const PlaySyncState& state);
    void pollNow();

    // ===== 续播 =====
    void requestResume(std::function<void(const PlaySyncState&)> callback);

    // ===== 设备列表 =====
    void requestDevices(std::function<void(const QVector<DeviceVO>&)> callback);

    // ===== 离线队列 =====
    int  pendingOfflineCount() const;
    void flushOfflineQueue();

    // ===== WS 控制 =====
    ConnectionState connectionState() const { return m_connState; }

signals:
    void remoteStateChanged(const PlaySyncState& state, SyncSource src);
    void connectionStateChanged(ConnectionState state);
    void pushAccepted(qint64 version);
    void pushRejected(const QString& reason);
    void deviceListChanged(const QVector<DeviceVO>& devices);

private slots:
    void onPollTimer();
    void onWsConnected();
    void onWsDisconnected();
    void onWsTextMessageReceived(const QString& msg);
    void onWsError();
    void onHeartbeatTimer();
    void scheduleReconnect();

private:
    void setState(ConnectionState s);
    void handleStateMessage(const QJsonObject& data, SyncSource src);
    void doPush(const PlaySyncState& state);
    void enqueueIfOffline(const PlaySyncState& state);

    HttpClient* m_http = nullptr;
    QPointer<QWebSocket> m_ws;   // ★ QPointer 防悬空
    QTimer* m_pollTimer = nullptr;
    QTimer* m_heartbeatTimer = nullptr;
    QTimer* m_reconnectTimer = nullptr;

    QUrl m_wsUrl;
    ConnectionState m_connState = ConnectionState::Disconnected;
    int m_reconnectAttempt = 0;

    // 离线队列
    std::unique_ptr<SyncOfflineQueue> m_offlineQueue;

    // 设备信息 (启动时从 QSettings 读取,无则生成 UUID)
    QString m_deviceId;
    QString m_deviceName;

    static constexpr int kPollIntervalMs = 5000;
    static constexpr int kHeartbeatIntervalMs = 30000;
    static constexpr int kReconnectBaseMs = 1000;
    static constexpr int kReconnectMaxMs = 30000;
};

} // namespace sc::sync
```

### 8.4 SyncCoordinator 重构 (续播交互)

```cpp
namespace sc::sync {

class SyncCoordinator : public QObject {
    Q_OBJECT
public:
    explicit SyncCoordinator(PlayerController* player,
                             NetworkService* net,
                             SyncClient* sync,
                             QObject* parent = nullptr);

    void start();
    void stop();
    void onUserLogin();   // 登录成功后触发续播检查
    void onUserLogout();

signals:
    void continuePlaybackRequested(const PlaySyncState& remoteState);
    void deviceListChanged(const QVector<DeviceVO>& devices);

private slots:
    void onLocalStateChanged();      // PlayerController 信号 → push
    void onRemoteStateChanged(const PlaySyncState& state, SyncSource src);
    void onProgressUpdated(double cur, double dur, bool playing);

private:
    void checkContinuePlayback();
    void applyRemoteState(const PlaySyncState& state, bool smooth);
    void fetchAndResume(qint64 musicId, qint64 positionMs, bool isPlaying);

    PlayerController* m_player;
    NetworkService* m_net;
    SyncClient* m_sync;

    // 防止重复弹窗
    QElapsedTimer m_lastResumePrompt;
    QString m_lastPromptedMusicId;

    // 本地 push 节流 (1s 内多次变更合并)
    QTimer* m_pushDebounceTimer = nullptr;
    PlaySyncState m_pendingPush;
    bool m_applyingRemote = false;  // 防止 onLocalStateChanged 在 applyRemoteState 期间触发 push

    static constexpr int kResumePromptCooldownMs = 300000;  // 5 分钟
    static constexpr int kSmoothSeekThresholdMs = 3000;     // < 3s 平滑, ≥ 3s 直接 seek
    static constexpr int kPushDebounceMs = 1000;
};

} // namespace sc::sync
```

### 8.5 关键交互逻辑

#### 8.5.1 续播检查 (登录后)

```cpp
void SyncCoordinator::onUserLogin() {
    // 延迟 500ms 等 HttpClient token 设置完成
    QTimer::singleShot(500, this, [this] {
        m_sync->start();
        checkContinuePlayback();
    });
}

void SyncCoordinator::checkContinuePlayback() {
    m_sync->requestResume([this](const PlaySyncState& remote) {
        if (remote.isNull()) return;
        if (remote.musicId == m_player->currentSongId()) {
            applyRemoteState(remote, true);   // 同一首歌: 平滑 seek
        } else {
            // 不同歌: 弹窗 (5 分钟冷却)
            if (m_lastResumePrompt.hasExpired(kResumePromptCooldownMs) &&
                m_lastPromptedMusicId != QString::number(remote.musicId)) {
                emit continuePlaybackRequested(remote);
                m_lastResumePrompt.start();
                m_lastPromptedMusicId = QString::number(remote.musicId);
            }
        }
    });
}
```

#### 8.5.2 平滑进度过渡

```cpp
void SyncCoordinator::applyRemoteState(const PlaySyncState& state, bool smooth) {
    m_applyingRemote = true;  // 抑制本地 push
    auto guard = qScopeGuard([this] { m_applyingRemote = false; });

    if (state.musicId != m_player->currentSongId()) {
        fetchAndResume(state.musicId, state.positionMs, state.isPlaying);
        return;
    }

    // 同一首歌
    qint64 currentPos = m_player->audioEngine()->position();
    qint64 diff = qAbs<qint64>(state.positionMs - currentPos);

    if (diff < 500) return;  // < 500ms: 忽略,避免无意义 seek

    if (smooth && diff < kSmoothSeekThresholdMs) {
        // < 3s: UI 平滑过渡 (网易云做法: 进度条幽灵效果)
        emit smoothProgressRequested(currentPos, state.positionMs);
    } else {
        // ≥ 3s: 直接 seek + loading
        m_player->seekToFraction(state.positionMs / (double)state.durationMs);
    }

    if (state.isPlaying != m_player->isPlaying()) {
        m_player->togglePlay();
    }
}
```

### 8.6 集成点

| 集成点 | 文件 | 改动 |
|---|---|---|
| `ApplicationContext::initialize()` | [ApplicationContext.cpp](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/application/ApplicationContext.cpp) | 创建 `SyncClient` + `SyncCoordinator`,注入 `PlayerController` |
| `PlayerController` 构造函数 | [PlayerController.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/application/PlayerController.h) | 接收 `SyncCoordinator*`;`progressUpdated` 信号连接到 `SyncCoordinator::onProgressUpdated` |
| `MainWindow` 登录成功回调 | `MainWindow.cpp` | 调用 `syncCoordinator->onUserLogin()` |
| `MainWindow` 登出 | `MainWindow.cpp` | 调用 `syncCoordinator->onUserLogout()` |
| 设置页 | `SettingsDialog.cpp` | 新增"同步设置"分组:总开关、子开关、设备列表入口 |

### 8.7 QPointer / 生命周期 (硬约束)

> 复用项目内存规则:
> - 所有 Qt 动画成员变量必须用 `QPointer` 包裹。
> - 动画对象不使用 `DeleteWhenStopped + 手动 delete`。
> - `QWebSocket*` 在 `SyncClient` 中用 `QPointer<QWebSocket>` 包裹,断开连接后置空,避免悬空。
> - 离线队列持久化: `QSettings` 写入 JSON 序列化字符串,启动时反序列化。
> - `stop()` 中停止所有定时器、关闭 WS、清空队列。

---

## 9. Vue 客户端实现规范

### 9.1 目录结构

```
frontend-vue-web/src/
├── api/modules/
│   └── sync.js                    ← 新增: 同步 API
├── composables/
│   ├── useSync.js                 ← 新增: 同步逻辑组合式函数
│   ├── useWebSocket.js            ← 新增: 通用 WS 封装 (重连/心跳)
│   └── useEventBus.js             ← 现有
├── store/
│   ├── sync.js                    ← 新增: Pinia store
│   └── player.js                  ← 修改: 集成同步钩子
├── components/
│   └── sync/
│       ├── ContinuePlaybackDialog.vue  ← 新增
│       ├── DeviceListPanel.vue         ← 新增
│       └── SyncStatusIndicator.vue     ← 新增
└── utils/
    └── deviceId.js                ← 新增: 设备 ID 生成 + localStorage 持久化
```

### 9.2 API 模块

```javascript
// src/api/modules/sync.js
import api from '../request'

const DEVICE_ID_KEY = 'sc_device_id'
const DEVICE_NAME_KEY = 'sc_device_name'

export function getOrCreateDeviceId() {
  let id = localStorage.getItem(DEVICE_ID_KEY)
  if (!id) {
    id = crypto.randomUUID()
    localStorage.setItem(DEVICE_ID_KEY, id)
  }
  return id
}

export function getDeviceName() {
  let name = localStorage.getItem(DEVICE_NAME_KEY)
  if (!name) {
    const ua = navigator.userAgent
    const browser = /Chrome/.test(ua) ? 'Chrome' : /Firefox/.test(ua) ? 'Firefox' : 'Browser'
    const os = /Windows/.test(ua) ? 'Windows' : /Mac/.test(ua) ? 'macOS' : /Linux/.test(ua) ? 'Linux' : 'Unknown'
    name = `${browser}-${os}`
    localStorage.setItem(DEVICE_NAME_KEY, name)
  }
  return name
}

export function pushSyncState(payload) {
  return api.post('/v1/sync/push', {
    ...payload,
    deviceId: getOrCreateDeviceId(),
    deviceName: getDeviceName()
  })
}

export function pollSyncState() {
  return api.get('/v1/sync/poll')
}

export function resumeSyncState() {
  return api.get('/v1/sync/resume', { headers: { 'X-Device-Id': getOrCreateDeviceId() } })
}

export function getDevices() {
  return api.get('/v1/sync/devices')
}

// ★ v0.3 已删除: ackSyncVersion() — 状态同步非 MQ/订单/支付, ACK 无业务价值
```

### 9.3 Pinia Store

```javascript
// src/store/sync.js
import { defineStore } from 'pinia'
import { ref, computed } from 'vue'
import * as syncApi from '@/api/modules/sync'
import { useWebSocket } from '@/composables/useWebSocket'
import { usePlayerStore } from './player'
import { useAuthStore } from './auth'
import { Events, busEmit } from '@/composables/useEventBus'

export const useSyncStore = defineStore('sync', () => {
  const remoteState = ref(null)
  const devices = ref([])
  const connectionState = ref('disconnected')
  const lastSyncTime = ref(null)
  const offlineQueue = ref([])

  const isOnline = computed(() => connectionState.value === 'connected')

  let ws = null
  let pollTimer = null
  let pushDebounceTimer = null
  let lastPushedSignature = ''

  function connectWs() {
    if (!useAuthStore().isLoggedIn) return
    const token = localStorage.getItem('accessToken')
    const deviceId = syncApi.getOrCreateDeviceId()
    const deviceName = encodeURIComponent(syncApi.getDeviceName())
    const url = `${import.meta.env.VITE_WS_BASE_URL || 'ws://localhost:8081/ws'}/sync?token=${token}&deviceId=${deviceId}&deviceName=${deviceName}&platform=web`
    ws = useWebSocket(url, {
      onOpen: () => { connectionState.value = 'connected'; flushOfflineQueue() },
      onClose: () => { connectionState.value = 'reconnecting'; startPolling() },
      onMessage: handleMessage
    })
  }

  function handleMessage(msg) {
    if (msg.type === 'state_changed') {
      remoteState.value = msg.data
      applyRemoteState(msg.data)
    } else if (msg.type === 'device_list_changed') {
      devices.value = msg.data
    }
  }

  function applyRemoteState(state) {
    const player = usePlayerStore()
    if (state.musicId !== player.current?.musicId) {
      busEmit(Events.SYNC_CONTINUE_REQUESTED, state)
    } else {
      const diff = Math.abs(state.positionMs / 1000 - player.currentTime)
      if (diff > 0.5 && diff < 3) {
        busEmit(Events.SYNC_SMOOTH_SEEK, state.positionMs / 1000)
      } else if (diff >= 3) {
        player.seek(state.positionMs / 1000)
      }
    }
  }

  function pushLocalState() {
    if (pushDebounceTimer) clearTimeout(pushDebounceTimer)
    pushDebounceTimer = setTimeout(() => {
      const player = usePlayerStore()
      if (!player.current) return
      const sig = `${player.current.musicId}-${player.currentTime.toFixed(0)}-${player.isPlaying}`
      if (sig === lastPushedSignature) return
      lastPushedSignature = sig

      doPush({
        musicId: player.current.musicId,
        musicName: player.current.name,
        artist: player.current.artist,
        coverUrl: player.current.cover,
        positionMs: Math.floor(player.currentTime * 1000),
        durationMs: Math.floor(player.duration * 1000),
        isPlaying: player.isPlaying,
        playMode: player.playMode,
        clientTimestamp: Date.now()
      })
    }, 1000)
  }

  async function doPush(payload) {
    try {
      await syncApi.pushSyncState(payload)
      lastSyncTime.value = new Date().toISOString()
    } catch (e) {
      offlineQueue.value.push(payload)
    }
  }

  function startPolling() {
    if (pollTimer) return
    pollTimer = setInterval(async () => {
      try {
        const data = await syncApi.pollSyncState()
        if (data) applyRemoteState(data)
      } catch {}
    }, 5000)
  }

  function stopPolling() {
    if (pollTimer) { clearInterval(pollTimer); pollTimer = null }
  }

  async function checkContinuePlayback() {
    try {
      const state = await syncApi.resumeSyncState()
      if (state && state.musicId) {
        busEmit(Events.SYNC_CONTINUE_REQUESTED, state)
      }
    } catch {}
  }

  async function flushOfflineQueue() {
    while (offlineQueue.value.length > 0) {
      const payload = offlineQueue.value.shift()
      await doPush(payload)
    }
  }

  function start() { connectWs(); checkContinuePlayback() }
  function stop() { ws?.close(); stopPolling() }

  return {
    remoteState, devices, connectionState, lastSyncTime, isOnline,
    start, stop, pushLocalState, checkContinuePlayback, flushOfflineQueue
  }
})
```

### 9.4 UI 组件

```vue
<!-- src/components/sync/ContinuePlaybackDialog.vue -->
<template>
  <Transition name="slide-up">
    <div v-if="visible" class="continue-playback-dialog">
      <div class="dialog-content">
        <img :src="state.coverUrl" class="cover" />
        <div class="info">
          <div class="title">上次在 {{ state.activeDeviceName }} 播放到</div>
          <div class="song">{{ state.name }} - {{ state.artist }}</div>
          <div class="position">{{ formatTime(state.positionMs) }} / {{ formatTime(state.durationMs) }}</div>
        </div>
        <div class="actions">
          <button @click="continuePlay">继续播放</button>
          <button @click="dismiss">忽略</button>
        </div>
      </div>
    </div>
  </Transition>
</template>
```

---

## 10. 核心交互流程

### 10.1 首次启动续播流程

```
[用户] 打开 Vue Web 端 (已登录)
   │
   ▼
[Vue] useSyncStore.start()
   │
   ├──► connectWs() ──► [Backend] WS 握手 (校验 JWT)
   │                         │
   │                         ▼
   │                    [Backend] WSManager.register()
   │                         │  UPDATE user_device SET is_online=1
   │                         ▼
   │                    [Backend] 广播 device_list_changed → 其他端
   │
   └──► checkContinuePlayback()
            │
            ▼
       [Backend] GET /v1/sync/resume (excludeDeviceId=当前)
            │
            ▼
       [Backend] PlaySyncService.resume()
            │  SELECT user_play_state WHERE user_id=?
            │  若 device_id == excludeDeviceId → 返回空
            │  否则返回最新状态
            ▼
       [Vue] 收到 state
            │
            ├── state.musicId == current.musicId?
            │       └── 是 → 平滑 seek
            │       └── 否 → emit SYNC_CONTINUE_REQUESTED
            │                   │
            │                   ▼
            │              [ContinuePlaybackDialog] 显示
            │                   │
            │                   ├── "继续播放" → player.play(state) + seek
            │                   └── "忽略" → 关闭, 5 分钟内不再打扰
            ▼
[Vue] 接下来开始 push 本地状态
```

### 10.2 跨端实时同步流程

```
[Qt 端] 用户点击"下一首"
   │
   ▼
[Qt] PlayerController 切歌 → SyncCoordinator.onLocalStateChanged()
   │
   ▼ (节流 1s)
[Qt] SyncClient.pushState(state)
   │
   ├── REST: POST /v1/sync/push ──► [Backend]
   │                                     │
   │                                     ▼
   │                              [Backend] PlaySyncService.push()
   │                                     │
   │                                     ├── SELECT user_play_state (当前状态)
   │                                     ├── LWW 仲裁 (clientTimestamp vs updated_at)
   │                                     ├── UPDATE (乐观锁 version+1)
   │                                     ├── DEL Redis playsync:{uid}  (失效缓存)
   │                                     ├── UPDATE user_device (心跳)
   │                                     └── WSManager.broadcast(userId, vo)
   │                                              │
   │                                              ▼ (单机内存直连)
   ▼                                       [Vue] WS session 收到 state_changed
[Qt] 收到 pushAccepted(version)                 │
                                                ▼
                                         [Vue] applyRemoteState()
                                                │
                                                ├── 不同歌 → 弹窗"在 Qt 端切到 xxx,继续?"
                                                └── 同首歌 → 平滑 seek
```

### 10.3 设备离线/上线流程

```
[设备 A] WS 断开 (网络波动)
   │
   ▼
[Backend] WSHandler.afterConnectionClosed()
   │
   └── WSManager.unregister()
           │
           ├── 移除内存 session
           ├── UPDATE user_device SET is_online=0, last_seen_at=NOW(3)
           │   WHERE user_id=? AND device_id=?
           └── broadcastDeviceList(userId)
                   │
                   ▼
[设备 B] 收到 device_list_changed
   │
   ▼
[设备 B UI] DeviceListPanel 更新: 设备 A 灰显 + "离线"

———————————————————————————————————

[设备 A] 网络恢复,WS 重连 (指数退避)
   │
   ▼
[Backend] WS 握手 → WSManager.register()
   │
   ├── UPDATE user_device SET is_online=1
   └── broadcastDeviceList(userId)
           │
           ▼
[设备 B] 收到 → 设备 A 重新显示"在线"
```

### 10.4 冲突解决流程 (LWW)

```
T0: [Qt]   push {musicId=100, positionMs=5000, ts=1000}
T1: [Vue]  push {musicId=200, positionMs=0,    ts=1001}  (几乎同时)
   │
   ▼
[Backend] PlaySyncService.push() — MySQL 行锁串行化
   │
   ├── 处理 T0: SELECT version=0 → INSERT (version=1, updated_at=NOW)
   │       └── WSManager.broadcast → Vue 收到 musicId=100
   │
   └── 处理 T1: SELECT version=1, updated_at=T0 时间
           ├── ts=1001 > updated_at - 5s → 接受
           ├── UPDATE SET version=2 (乐观锁成功)
           └── WSManager.broadcast → Qt 收到 musicId=200
   │
   ▼
最终状态: musicId=200 (Vue 后到,胜出)
Qt 端: 收到推送,弹窗"在 Vue 端切到 xxx,继续?"
Vue 端: 自身 push 已知,不弹窗
```

---

## 11. 性能估算

### 11.1 容量估算

| 指标 | 计算 | 值 | 评估 |
|---|---|---|---|
| 单用户状态数据 | `user_play_state` 1 行 ≈ 300B | 300B | 可忽略 |
| 1 万活跃用户 MySQL 占用 | 10k × 300B | 3MB | 单表千万行无压力 |
| **push QPS (5s 节流,1k 在线)** | 1000 / 5 | 200 QPS | MySQL UPDATE 单机几千/s,**无压力** |
| **设备心跳 UPDATE (节流后)** | 1k / 30s + 200 push 触发的 heartbeat | ~67 UPDATE/s | 节流后比不节流(233 UPDATE/s)降 71% |
| poll QPS (WS 在线 80%) | 200 (兜底) | 200 QPS | Redis 缓存命中 P99 < 5ms;未启用缓存时 P99 < 30ms |
| WS 连接数 (1k 在线) | 1000 | 1k 长连接 | Spring 单节点 1 万连接无压力 |
| WS 内存 (单连接 ~10KB) | 1k × 10KB | 10MB | 可忽略 |

> **关键结论**:
> - 即使 1 万用户在线,MySQL 也只承受 ~270 UPDATE/s (push + heartbeat),远低于单机阈值(几千 UPDATE/s)。
> - **单机部署无需 Redis**: poll 直接查 MySQL,P99 < 30ms 完全可接受。
> - **10 万用户级别再启用 Redis**: 配置 `play-sync.cache.enabled=true`,poll P99 降至 < 5ms,业务代码零改动。

### 11.2 连接池/线程池 Sizing

| 组件 | 配置 | 公式 |
|---|---|---|
| Tomcat | max-threads=200 (现有) | QPS 400 × P99 50ms = 20 |
| HikariCP | maximum-pool-size=20 (现有) | QPS 400 × P99 10ms = 4 |
| syncWsExecutor | core=4, max=8 | WS 广播 IO 密集 |
| WS 容器 (Spring 默认) | 单节点 1 万连接 | 每连接 1 线程 (NIO 可优化) |

### 11.3 故障降级 (无需熔断器)

| 故障 | 客户端行为 | 服务端行为 |
|---|---|---|
| MySQL 不可达 | push 失败 → 进离线队列;poll 失败 → 用本地缓存 | 返回 503,记录 metric |
| **Redis 缓存未启用** (默认) | 无感知 | `NoOpPlaySyncCache` 直接返回 null,poll 回源 MySQL |
| **Redis 缓存异常** (启用时) | 无感知 | `RedisPlaySyncCache` 静默降级,poll 回源 MySQL,记 warn 日志 |
| WS 断开 | 自动降级为 5s polling | WSManager 自动 unregister |
| 客户端 push 失败 | 进离线队列,联网后 flush | — |
| JWT 过期 | 触发 refresh,失败则停止同步 | — |

> **天然降级**: 同步失败时,客户端本地播放完全不受影响(只是失去跨端同步),无需 CircuitBreaker 状态机。这是"同步作为可选增强"的设计哲学。

### 11.4 压测方案 (JMeter)

| 场景 | 并发 | 持续 | 目标 |
|---|---|---|---|
| push 峰值 | 2000 用户 / 5s 一次 | 10 min | P99 < 200ms, 错误率 < 0.1% |
| poll 峰值 (缓存命中) | 2000 用户 / 5s 一次 | 10 min | P99 < 50ms |
| poll 峰值 (缓存失效) | 2000 用户 / 30s 一次 | 10 min | P99 < 300ms |
| WS 连接保持 | 1 万长连接 | 30 min | 无内存泄漏,心跳正常 |
| WS 推送广播 | 1 push → 1k 订阅者 | 5 min | P99 推送延迟 < 500ms |
| 故障注入 (MySQL down) | 持续 push | 1 min | 503 返回 < 100ms, 客户端降级 |
| 重连风暴 | 1k 客户端同时重连 | 5 min | 1 分钟内全部恢复 |

---

## 12. 可观测性

### 12.1 黄金信号

| 信号 | 指标 | 告警阈值 |
|---|---|---|
| **延迟** | `sync_push_duration_seconds` (P50/P95/P99) | P99 > 500ms 持续 5min |
| **流量** | `sync_push_qps` / `sync_poll_qps` / `sync_ws_connections` | WS < 100 突降 50% |
| **错误** | `sync_push_errors_total` (按 code 分类) | 5xx 错误率 > 1% 持续 2min |
| **饱和** | `hikari_pool_active` / `tomcat_threads_busy` | 连接池 > 80% |

### 12.2 Prometheus 指标

```java
@Timed(value = "sync_push_duration", percentiles = {0.5, 0.95, 0.99})
public PushResult push(PushStateDTO dto, Long userId) { ... }

// Counter: push 拒绝次数 (按 reason 标签)
Counter.builder("sync_push_rejected_total")
    .tag("reason", "stale_state")
    .register(registry);

// Gauge: WS 连接数
Gauge.builder("sync_ws_connections", wsManager::totalConnections)
    .register(registry);

// Gauge: 在线设备数
Gauge.builder("sync_online_devices", () -> deviceMapper.countOnline())
    .register(registry);

// Gauge: 缓存命中率
Gauge.builder("sync_cache_hit_ratio", cacheStats::hitRatio)
    .register(registry);
```

### 12.3 结构化日志

```json
{
  "timestamp": "2026-07-20T10:30:45.123",
  "level": "INFO",
  "logger": "c.s.s.i.p.PlaySyncServiceImpl",
  "traceId": "a1b2c3d4",
  "userId": 1001,
  "deviceId": "qt-abc123",
  "event": "push_accepted",
  "musicId": 50000,
  "positionMs": 120000,
  "version": 42,
  "latencyMs": 12,
  "msg": "push accepted"
}
```

**必填字段**: `traceId` / `userId` / `deviceId` / `event` / `latencyMs`。

### 12.4 TraceId 透传

- HTTP 入口: `JwtAuthFilter` 读取 `X-Trace-Id` 头(无则生成),放入 MDC + 响应头。
- WS 入口: 握手时生成 `traceId`,放入 `session.getAttributes()`。
- 客户端: 收到 push 响应中的 `X-Trace-Id`,记录到本地日志。

---

## 13. 测试策略

### 13.1 单元测试

| 层 | 框架 | 覆盖率 | 关键用例 |
|---|---|---|---|
| 后端 Service | JUnit 5 + Mockito | > 85% | LWW 仲裁 / 乐观锁冲突 / 缓存失效 |
| 后端 WebSocketManager | JUnit 5 | > 80% | 注册/注销/广播 |
| Qt | QtTest | > 70% | SyncClient 状态 / 离线队列 / 编解码 |
| Vue | Vitest | > 70% | useSync / Pinia store 状态机 |

```java
@Test
void should_reject_stale_state() {
    // given: 服务端 updated_at = 10000
    UserPlayStateEntity current = entity(1L, 100L, 1L, 10000L);
    when(playStateMapper.selectById(1L)).thenReturn(current);

    // when: 客户端时间戳 4000 (落后 6s)
    PushStateDTO dto = dto(200L, 4000L);
    PushResult result = service.push(dto, 1L);

    // then
    assertThat(result.getAccepted()).isFalse();
    assertThat(result.getRejectReason()).isEqualTo("stale_state");
}

@Test
void should_apply_lww_when_concurrent_push() {
    UserPlayStateEntity current = entity(1L, 100L, 1L, 1000L);
    when(playStateMapper.selectById(1L)).thenReturn(current);
    when(playStateMapper.updateByIdWithVersion(any(), eq(1L))).thenReturn(1);

    PushStateDTO newCmd = dto(200L, 1001L);  // 更晚的时间戳
    PushResult result = service.push(newCmd, 1L);

    assertThat(result.getAccepted()).isTrue();
    verify(wsManager).broadcast(eq(1L), any());
    // ★ 通过 PlaySyncCache 接口验证,而非 RedisTemplate (NoOpCache/RedisCache 均适用)
    verify(cache).evict(eq(1L));
}
```

### 13.2 集成测试

- **后端**: Testcontainers 启动 MySQL (+ 可选 Redis),跑端到端 push → poll → resume → listDevices 流程。同时验证 `cache-enabled=false`(NoOpCache)与 `cache-enabled=true`(RedisCache)两种配置下行为一致。
- **Qt**: QtTest + 本地 mock server (QHttpServer) 模拟后端。
- **Vue**: Vitest + msw (Mock Service Worker) 模拟 API + WS。

### 13.3 端到端测试

| 场景 | 步骤 | 验证 |
|---|---|---|
| 续播 | Qt 播放到 1:30 → 关闭 Qt → 打开 Vue | Vue 弹窗显示"上次在 Qt 播放到 1:30" |
| 实时同步 | Qt + Vue 同时在线,Qt 切歌 | Vue 1s 内收到 WS 推送并弹窗 |
| 设备列表 | Qt + Vue 同时在线 | 双方设备列表显示 2 个在线设备 |
| 离线补偿 | Vue 断网 → Qt 切歌 3 次 → Vue 联网 | Vue 联网后 flush 离线队列,5s 内同步到最新 |
| 冲突解决 | Qt + Vue 同时 push 不同歌 | LWW 胜出方状态被双方接受 |
| WS 断线降级 | Vue 在线时拔网线 | 自动降级为 5s polling,恢复后回 WS |

---

## 14. 任务拆解与里程碑

### Phase 1: 后端 v1 API + 数据模型 (2 天)

| 任务 | 工时 |
|---|---|
| 创建 `user_play_state` / `user_device` 表 + DDL | 0.5d |
| 扩展 `user_history` 表 (新增 position_ms/duration_ms/device_id) | 0.5d |
| 新增 `PushStateDTO` / `PlaySyncStateVO` / `DeviceVO` / `PushResult` | 0.5d |
| 重构 `PlaySyncServiceImpl` (MySQL 主路径 + LWW 乐观锁 + PlaySyncCache 接口) | 1d |
| 新增 `PlaySyncCache` 接口 + `NoOpPlaySyncCache` / `RedisPlaySyncCache` 两实现 | 0.3d |
| `PlaySyncController` v1 接口 (push/poll/resume/devices) | 0.5d |
| 单元测试 + 集成测试 | 1d |

> 相比 v0.1 (3 天) 减少 1 天: 无需 PlaySyncRedisFacade / DeviceRegistryFacade 两个 Facade。

### Phase 2: Qt 客户端双通道 (2.5 天)

| 任务 | 工时 |
|---|---|
| `domain/PlaySyncState.h` 领域模型 | 0.3d |
| `SyncMessageCodec` 编解码 | 0.3d |
| `SyncOfflineQueue` 离线队列 (QSettings) | 0.5d |
| 重构 `SyncClient` (REST + WS + 离线队列) | 1d |
| 重构 `SyncCoordinator` (续播交互 + 平滑 seek) | 0.7d |
| `ContinuePlaybackDialog` + `DeviceListWidget` UI | 0.5d |
| 集成到 `ApplicationContext` / `PlayerController` | 0.3d |
| QtTest 单元测试 | 0.5d |

> 相比 v0.1 (3 天) 减少 0.5 天: 无需 SyncConnectionFSM / SyncCircuitBreaker。

### Phase 3: Vue 客户端完整实现 (2 天)

| 任务 | 工时 |
|---|---|
| `api/modules/sync.js` | 0.3d |
| `composables/useWebSocket.js` 通用 WS | 0.5d |
| `store/sync.js` Pinia store | 0.7d |
| `ContinuePlaybackDialog.vue` + `DeviceListPanel.vue` + `SyncStatusIndicator.vue` | 0.8d |
| 集成到 `store/player.js` + 路由 hook | 0.3d |
| Vitest 单元测试 | 0.5d |

### Phase 4: WebSocket 实时通道 (1.5 天)

| 任务 | 工时 |
|---|---|
| `PlaySyncWSHandler` + `WebSocketInterceptor` | 0.5d |
| `WebSocketManager` (单机内存广播) | 0.5d |
| Qt `QWebSocket` 客户端集成 | 0.3d |
| Vue WS 客户端集成 | 0.3d |
| 心跳/重连/降级测试 | 0.5d |

> 相比 v0.1 (2 天) 减少 0.5 天: 无需 Redis Pub/Sub 跨节点订阅。

### Phase 5: 可观测 + 压测 + 灰度 (1.5 天)

| 任务 | 工时 |
|---|---|
| Prometheus 指标埋点 | 0.3d |
| 结构化日志 + TraceId 透传 | 0.3d |
| AlertManager 规则配置 | 0.2d |
| JMeter 压测脚本 + 执行 | 0.7d |

> 相比 v0.1 (2 天) 减少 0.5 天: 监控对象减少(无 Redis 多结构)。

**总工期**: 9.5 人日 (vs v0.1 的 12 人日,**减少 ~20%**)

### 里程碑

| 里程碑 | 日期 (预计) | 交付物 |
|---|---|---|
| M1: 后端 v1 API Ready | T+2d | 可独立联调的 REST API |
| M2: Qt 双通道联调通过 | T+4.5d | Qt 端续播 + 实时同步可用 |
| M3: Vue 端联调通过 | T+6.5d | 三端联调通过 |
| M4: WebSocket 实时通道上线 | T+8d | 全端实时同步 |
| M5: 全量灰度发布 | T+9.5d | 监控告警完备 |

---

## 15. 风险与未决事项

### 15.1 风险矩阵

| 风险 | 概率 | 影响 | 缓解 |
|---|---|---|---|
| MySQL 单点故障 | 低 | 高 | 主从复制 + 后续可上 MGR;客户端降级本地播放 |
| WS 单节点连接上限 (1 万) | 低 | 中 | 后续多节点 + Redis Pub/Sub 跨节点广播 (扩展点已留) |
| 客户端时钟漂移导致 LWW 误判 | 中 | 中 | 服务端 `updated_at` 为主,clientTimestamp ±5s 容忍 |
| 设备 ID 冲突 (用户清缓存) | 低 | 低 | UUID v4 冲突概率 ~10^-37,可忽略 |
| 大量历史归档导致 MySQL 慢查询 | 低 | 中 | `user_history` 加 `(user_id, play_time)` 索引,90 天清理 |
| WS 连接风暴 (网络恢复后) | 中 | 高 | 客户端指数退避 + jitter,服务端限流 100 连接/IP/s |

### 15.2 扩展点 (单节点 → 多节点)

当 SpringBoot 扩展到多节点时,**仅需改造 `WebSocketManager.broadcast`**,业务层无需变更。届时 Redis 自然从"可选缓存"升级为"必备基础设施"(同时承担 Pub/Sub 跨节点广播 + poll 缓存):

```java
// v0.3 (单节点,默认配置): 内存直连 + NoOpCache
public void broadcast(Long userId, PlaySyncStateVO state) {
    Set<WebSocketSession> sessions = userSessions.get(userId);
    // ... 直接发送
}

// v1.0 (多节点): Redis Pub/Sub 跨节点 + RedisCache 缓存
//   届时配置: play-sync.cache.enabled=true (强依赖 Redis)
public void broadcast(Long userId, PlaySyncStateVO state) {
    redisTemplate.convertAndSend("syncch:" + userId, toJson(state));
    // 本节点订阅者直接发送
    localBroadcast(userId, state);
}

// 各节点订阅 syncch:{userId},收到消息后 localBroadcast
```

> 这是**单一扩展点**,符合开闭原则。当前不做,避免过度设计。多节点上线时,Redis 从"可选缓存"变为"必备基础设施",但**业务层 `PlaySyncService` 代码无需任何变更**——这是 v0.3 可插拔设计的核心收益。

### 15.3 待澄清 `[Assumption]`

| # | 问题 | 默认假设 | 需确认 |
|---|---|---|---|
| Q1 | 是否需要"远程控制"功能 (A 端控制 B 端播放/暂停)? | 否,本期仅同步状态 | ☐ |
| Q2 | 是否支持"播放队列同步" (A 端队列 → B 端队列)? | 否,仅同步当前曲目 | ☐ |
| Q3 | Mini App 端何时接入? | 本期只读 poll,后续 push | ☐ |
| Q4 | 续播弹窗是否支持"以后不再提示"? | 否,5 分钟冷却即可 | ☐ |
| Q5 | 设备名是否可由用户自定义? | 否,自动生成 | ☐ |
| Q6 | WS 是否启用 TLS (wss://)? | 生产环境必须 | ☐ |
| Q7 | 是否需要"播放模式同步" (A 端 loop → B 端也 loop)? | 否,每端独立 | ☐ |
| Q8 | Redis 缓存是否必须? | **否,默认关闭**(`play-sync.cache-enabled=false`),单机部署无需启动 Redis;10 万用户级别再 enable,业务代码零改动 (见 §5.4) | ☐ |

---

## 16. 参考资料

### 16.1 内部文档

- [01_architecture.md](file:///g:/GitLocal/lzjGlobalVideo/docs/01_architecture.md) — 系统总架构
- [03_module_specification.md](file:///g:/GitLocal/lzjGlobalVideo/docs/03_module_specification.md) — 模块规范
- [06_api_design.md](file:///g:/GitLocal/lzjGlobalVideo/docs/06_api_design.md) — API 设计规范
- [11_database.md](file:///g:/GitLocal/lzjGlobalVideo/docs/11_database.md) — 数据库规范

### 16.2 关键代码

- 后端: [PlaySyncController.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/controller/common/PlaySyncController.java) / [PlaySyncServiceImpl.java](file:///g:/GitLocal/lzjGlobalVideo/backend-springboot/src/main/java/com/soniccoveradio/service/impl/playsync/PlaySyncServiceImpl.java)
- Qt: [SyncClient.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/service/sync/SyncClient.h) / [SyncCoordinator.h](file:///g:/GitLocal/lzjGlobalVideo/client-qt-desktop/src/application/SyncCoordinator.h)
- Vue: [store/player.js](file:///g:/GitLocal/lzjGlobalVideo/frontend-vue-web/src/store/player.js) / [api/modules/history.js](file:///g:/GitLocal/lzjGlobalVideo/frontend-vue-web/src/api/modules/history.js)

### 16.3 外部参考

- Spring WebSocket: https://docs.spring.io/spring-framework/reference/web/websocket.html
- QWebSocket: https://doc.qt.io/qt-6/qwebsocket.html
- MDN WebSocket API: https://developer.mozilla.org/en-US/docs/Web/API/WebSocket
- 网易云音乐跨端续播体验 (竞品分析)

---

## 附录 A: 配置项汇总

```yaml
# backend-springboot/src/main/resources/application.yml (新增)
vibemusic:
  play-sync:
    poll-interval-ms: 5000              # 统一: Qt/Vue polling 间隔
    push-debounce-ms: 1000              # 客户端 push 节流
    ws-heartbeat-ms: 30000              # WS 心跳间隔
    ws-timeout-ms: 60000                # WS 超时
    cache-enabled: false                # ★ Redis 缓存开关 (默认关闭,10 万用户级别再 true)
    cache-ttl-seconds: 30               # poll 结果缓存 TTL (仅 cache-enabled=true 时生效)
    heartbeat-flush-interval-ms: 30000  # 设备心跳 UPDATE 节流阈值
    offline-queue-max-size: 100         # 客户端离线队列上限
    reconnect-base-ms: 1000
    reconnect-max-ms: 30000
    rate-limit-per-user-qps: 10
    lww-tolerance-ms: 5000              # LWW 时间戳容忍度
```

```cpp
// client-qt-desktop SyncClient.h (统一常量)
static constexpr int kPollIntervalMs        = 5000;
static constexpr int kHeartbeatIntervalMs   = 30000;
static constexpr int kReconnectBaseMs       = 1000;
static constexpr int kReconnectMaxMs        = 30000;
static constexpr int kPushDebounceMs        = 1000;
static constexpr int kOfflineQueueMaxSize   = 100;
static constexpr int kSmoothSeekThresholdMs = 3000;
```

---

## 附录 B: v0.2 → v0.3 删除/变更清单

| 删除/变更项 | v0.2 (旧) | v0.3 (新) | 删除/变更理由 |
|---|---|---|---|
| `state_ack` WS 消息类型 | 客户端 push `{"type":"state_ack","version":N}` | **删除** | 状态同步非 MQ/订单/支付,5s 后下一次 push 即覆盖,ACK 无业务价值 |
| `heartbeat_ack` REST 接口 `/v1/sync/ack` | `POST /v1/sync/ack {version}` | **删除** | 同上,后端无消费者,纯冗余 |
| `PlaySyncService.ack()` 方法 | `ack(userId, deviceId, version) → void` | **删除** | 同上,Service 不再提供 |
| Vue `ackSyncVersion()` API | `api.post('/v1/sync/ack', {version})` | **删除** | 同上,前端不再调用 |
| **`user_play_state` 表语义** | PRIMARY KEY(user_id) (隐含一人一条) | **明确文档化**: 表名注释 + 列注释 + 章节说明 全部声明"一人一条",DDL 含 `PRIMARY KEY(user_id)` 硬约束 | resume 逻辑简洁,避免历史状态污染;防止后续维护误改为多条 |
| **设备心跳 UPDATE 频率** | 每次 30s WS heartbeat 直接 UPDATE `user_device.last_seen_at` | **节流**: 内存 `ConcurrentHashMap<deviceKey, lastFlushAt>`,仅当距上次 ≥30s 才 UPDATE | push 5s 节流触发 heartbeat 时,不节流 200 UPDATE/s → 节流后 33 UPDATE/s,降低 83% |
| **Redis 定位** | 默认组件 (`cache-enabled=true`),Service 内联 `RedisTemplate` | **可插拔** (`@ConditionalOnProperty play-sync.cache.enabled`,默认 false) | 单机/小用户量无需启动 Redis;10 万用户再 enable,业务代码零改动 |
| `RedisTemplate` 直注入 Service | `private final RedisTemplate redisTemplate` | **删除**: Service 改依赖 `PlaySyncCache` 接口 | 通过接口隔离 + NoOp/Redis 两实现实现可插拔 |
| `PlaySyncCache` 抽象 | 不存在 (Redis 操作散落在 Service) | **新增接口 + 两实现** (`NoOpPlaySyncCache` 默认 / `RedisPlaySyncCache` 可插拔) | 可插拔基础,业务层不感知缓存存在 |
| `reqid:{userId}:{reqId}` Redis SETNX 幂等去重 | 提及作为可选实现 | **保留为"未来扩展"**: 本期不实现,启用 Redis 后再加,业务层不变 | LWW version 乐观锁已能处理重复写入 |
| `PlaySyncService` 业务方法列表 | `push / poll / resume / ack` | `push / poll / resume / listDevices` | 删除 ack 后,4 个清晰方法 |
| §13.1 测试用例验证 | `verify(redisTemplate).delete("playsync:1")` | `verify(cache).evict(eq(1L))` | 通过接口验证,NoOpCache/RedisCache 均适用 |
| §14 Phase 1 任务 | Redis 缓存混在 Service 实现里 | 拆出独立任务: `PlaySyncCache` 接口 + 两实现 (0.3d) | 让可插拔设计独立可见,便于评审 |

**v0.3 保留**(无变更):
- ✅ MySQL 为事实来源 (Source of Truth)
- ✅ LWW via MySQL `version` 乐观锁
- ✅ WebSocket 单机内存广播
- ✅ Poll 兜底降级 (WS 断开 → 5s polling)
- ✅ 离线队列 (Qt QSettings / Vue 内存)
- ✅ 续播交互 (ContinuePlaybackDialog,5 分钟冷却)
- ✅ 平滑 seek (<3s 渐进 / ≥3s 直接)
- ✅ 指数退避重连
- ✅ Prometheus 指标 + TraceId
- ✅ `user_device` 表 + WS register/unregister 必定 UPDATE is_online

**新增保留项**:
- ✅ PlaySyncCache 接口抽象 (NoOpCache 默认 / RedisCache 可插拔)
- ✅ 设备心跳节流 (heartbeatIfNeeded,30s flush interval)
- ✅ user_play_state 一人一条硬约束 (PRIMARY KEY(user_id) + 文档化)

---

## 附录 C: v0.1 → v0.2 删除清单

| 删除项 | 原位置 | 删除理由 |
|---|---|---|
| `PlaySyncRedisFacade` (Hash + INCR + Pub/Sub) | §8.2 | MySQL 为事实来源,Redis 仅作缓存 |
| `DeviceRegistryFacade` (ZSet 心跳) | §8.2 | 改 MySQL `user_device` 表 |
| Redis Pub/Sub 跨节点广播 | §4.3, §8.4 | 单节点无需,多节点再加 |
| Redis Stream (`synckbk:{uid}`) | §6.3 | 状态只关心最新,无需回放 |
| Redis INCR `syncseq:{uid}` | §6.3 | MySQL `version` 字段替代 |
| Redis ZSet `devices:{uid}` | §6.3 | MySQL `user_device` 表替代 |
| Redis Meta Hash `devices:meta:` | §6.3 | 同上 |
| Lua 脚本 (saveStateAndBumpVersion) | §8.2 | 一行 UPDATE SQL 替代 |
| `CircuitBreaker` (Closed/Open/Half-Open) | §9.1, §12.3 | 同步失败天然降级 |
| `SyncConnectionFSM` 类 | §9.1 | 用枚举 `ConnectionState` 即可 |
| DDD Aggregate/ValueObject/Command/Strategy/Decision | §5 | 简化为 3 个核心对象 |
| `syncArchiveExecutor` 线程池 | §8.5 | 无异步归档,MySQL 即时写入 |
| `syncPushExecutor` 线程池 | §8.5 | 单机直连无需 Redis 订阅 |
| 多级缓存 L1/L2/L3 | §6.4 | 单级 Redis 缓存 (30s TTL) |
| 缓存击穿/穿透/雪崩防护 | §6.4 | 同步场景不涉及 |
| DeviceRegistryService 独立接口 | §5.3.1 | 合并到 PlaySyncService |
| PlaySessionRepository 抽象 | §5.2 | 直接用 MyBatis Mapper |
| `PushStateCommand` Command 对象 | §5.1 | 直接用 DTO |
| `LWWArbiter` Strategy 类 | §5.2 | Service 内联 LWW 逻辑 |
| `StateChangedEvent` 事件对象 | §5.1 | 直接用 VO + WS broadcast |

**删除后保留**:
- ✅ OfflineQueue (Qt QSettings / Vue 内存)
- ✅ Poll + WebSocket 双通道 + 自动降级
- ✅ 强类型 DTO/VO
- ✅ LWW (MySQL version 实现)
- ✅ 续播交互 (ContinuePlaybackDialog)
- ✅ 设备列表 (MySQL user_device 表)
- ✅ 平滑 seek (<3s 渐进 / ≥3s 直接)
- ✅ 指数退避重连
- ✅ Prometheus 指标 + TraceId
- ✅ Feature Flag 灰度

---

## 附录 D: 评审检查表 (Reviewer)

- [ ] §1.2 假设清单是否全部确认?
- [ ] §4.4 技术选型是否有异议?
- [ ] §5.3 DDL 是否符合 DBA 规范?
- [ ] §6 API 契约是否与前端对齐?
- [ ] §7 后端分层是否符合硬约束?
- [ ] §8 Qt 集成点是否与现有 PlayerController 兼容?
- [ ] §9 Vue store 是否与现有 player.js 冲突?
- [ ] §11 容量估算是否覆盖业务峰值?
- [ ] §14 里程碑日期是否合理?
- [ ] §15.2 多节点扩展点是否清晰?

---

**文档结束** — 评审通过后进入 Phase 1 实施。
