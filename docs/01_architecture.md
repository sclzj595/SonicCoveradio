# SonicCoveradio 系统架构

## 概述

SonicCoveradio 遵循严格的分层架构，后端采用 Controller → Service → Facade → Mapper 的单向依赖模式，前端采用组件化架构，确保系统的可扩展性和可维护性。

## 整体架构图

```
┌─────────────────────────────────────────────────────────────────────────┐
│                          客户端层                                        │
│  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐  ┌──────────────┐ │
│  │  Vue Web     │  │  Qt Desktop  │  │  WeChat Mini │  │  Mobile App  │ │
│  │  (Vue3+Vite) │  │  (Qt6+C++)   │  │  Program     │  │  (预留)      │ │
│  └──────┬───────┘  └──────┬───────┘  └──────┬───────┘  └──────┬───────┘ │
└─────────│─────────────────│─────────────────│─────────────────│──────────┘
          │                 │                 │                 │
┌─────────▼─────────────────▼─────────────────▼─────────────────▼──────────┐
│                         API 网关层                                       │
│                    SpringBoot Backend (8080)                             │
│  ┌─────────────────────────────────────────────────────────────────────┐ │
│  │                    Controller 层                                    │ │
│  │  web/     qt/     mini/     common/                                 │ │
│  └─────────────────────────────────────────────────────────────────────┘ │
│                              │                                          │
│  ┌───────────────────────────▼─────────────────────────────────────────┐ │
│  │                    Service 层                                       │ │
│  │  auth/  music/  playlist/  like/  history/  search/  netease/      │ │
│  └───────────────────────────┬─────────────────────────────────────────┘ │
│                              │                                          │
│  ┌───────────────────────────▼─────────────────────────────────────────┐ │
│  │                    Facade 层                                        │ │
│  │  MinIoFacade    RedisSearchFacade    NeteaseApiFacade               │ │
│  └───────────────────────────┬─────────────────────────────────────────┘ │
│                              │                                          │
│  ┌───────────────────────────▼─────────────────────────────────────────┐ │
│  │                    Mapper 层                                        │ │
│  │  business/   netease/                                               │ │
│  └─────────────────────────────────────────────────────────────────────┘ │
└─────────────────────────────│────────────────────────────────────────────┘
                              │
┌─────────────────────────────▼────────────────────────────────────────────┐
│                        基础设施层                                        │
│  ┌──────────┐  ┌──────────┐  ┌──────────┐  ┌──────────────────────────┐ │
│  │  MySQL   │  │  Redis   │  │  MinIO   │  │  NeteaseCloudMusicApi   │ │
│  │  (3306)  │  │  (6379)  │  │  (9000)  │  │  Node.js (7000)         │ │
│  └──────────┘  └──────────┘  └──────────┘  └──────────────────────────┘ │
└─────────────────────────────────────────────────────────────────────────┘
```

## 后端分层架构

### Controller 层

负责接收 HTTP 请求，参数校验，调用 Service，并返回统一格式的响应。

```
Controller
    │
    ├── 参数校验 (@Valid)
    │
    ├── 调用 Service
    │
    └── 返回 Result<T>
```

### Service 层

业务逻辑层，包含接口定义和实现类。采用策略模式和工厂模式处理复杂业务。

```
Service Interface
    │
    └── ServiceImpl
            │
            ├── 业务逻辑处理
            │
            ├── 调用 Facade
            │
            └── 调用 Mapper
```

### Facade 层

封装第三方服务和复杂基础设施，隔离底层实现细节。

```
Facade
    │
    ├── MinIoFacade      → MinIO 对象存储
    ├── RedisSearchFacade → RedisSearch 全文搜索
    └── NeteaseApiFacade  → 网易云代理 API
```

### Mapper 层

数据访问层，基于 MyBatis-Plus 实现，负责与 MySQL 交互。

## 模块依赖图

### 允许的依赖

```
Controller ───────→ Service ───────→ Facade ───────→ Mapper
     │                  │                  │
     └──────────────────┴──────────────────┘
                             │
                             ▼
                        Entity/DTO/VO
```

### 禁止的依赖

- **Controller 不得直接调用 Mapper**
- **Service 不得直接调用第三方 SDK**（必须通过 Facade）
- **禁止循环依赖**
- **DTO、VO、Entity 必须完全隔离**

## 前端架构

### Vue Web

```
┌─────────────────────────────────────────────────────────────────┐
│                        views/                                   │
│    Home    Search    Likes    History    PlaylistDetail         │
├─────────────────────────────────────────────────────────────────┤
│                        components/                              │
│  AppHeader  PlayerBar  SongRow  FullScreenLyric  CommentModal   │
├─────────────────────────────────────────────────────────────────┤
│                        store/                                   │
│         auth.js   player.js   theme.js                          │
├─────────────────────────────────────────────────────────────────┤
│                        api/                                     │
│    modules/ (auth, music, playlist, search, ...)                │
│    request.js (统一请求封装)                                      │
├─────────────────────────────────────────────────────────────────┤
│                        utils/                                   │
│         format.js   lrc.js                                      │
└─────────────────────────────────────────────────────────────────┘
```

### Qt Desktop

```
┌─────────────────────────────────────────────────────────────────┐
│                        ui/                                      │
│  MainWindow  HomeWidget  SearchWidget  PlayerBar  ImmersivePlayer│
├─────────────────────────────────────────────────────────────────┤
│                        domain/                                  │
│  PlaybackStateMachine  PlaybackSession  PlaybackEventBus        │
├─────────────────────────────────────────────────────────────────┤
│                        service/                                 │
│         SearchService                                           │
├─────────────────────────────────────────────────────────────────┤
│                        repository/                              │
│         PlaybackRepository                                      │
├─────────────────────────────────────────────────────────────────┤
│                        core/                                    │
│  audio/  network/  lyric/  theme/  thread/                     │
└─────────────────────────────────────────────────────────────────┘
```

## 核心设计模式

### 策略模式

用于处理音乐来源切换和网易云代理策略。

```java
public interface MusicSourceStrategy {
    Result<PlayUrlVO> getPlayUrl(String musicId);
}

public class LocalMinIoStrategy implements MusicSourceStrategy { ... }
public class NeteaseProxyStrategy implements MusicSourceStrategy { ... }
```

### 工厂模式

用于根据条件创建不同的策略实例。

```java
public class MusicSourceFactory {
    public static MusicSourceStrategy create(String source) {
        // 根据来源创建对应的策略
    }
}
```

### 观察者模式

用于播放状态的发布和订阅。

```cpp
class PlaybackEventBus {
public:
    void subscribe(const QString& eventType, std::function<void(QVariant)> callback);
    void publish(const QString& eventType, const QVariant& data);
};
```

### 状态机模式

用于管理播放状态的转换。

```cpp
class PlaybackStateMachine {
    states: Idle, Playing, Paused, Stopped, Error
    transitions: play(), pause(), stop(), resume()
};
```

## 数据流

### 请求-响应流程

```
客户端                          后端
  │                                │
  │── HTTP 请求 ──→ Controller      │
  │                        │       │
  │                        ▼       │
  │                    Service      │
  │                        │       │
  │            ┌───────────┼───────────┐
  │            ▼           ▼           ▼
  │        Facade      Facade      Mapper
  │            │           │           │
  │            ▼           ▼           ▼
  │        Redis     MinIO/Node    MySQL
  │            │           │           │
  │            └───────────┴───────────┘
  │                        │
  │                        ▼
  │                    Result<T>
  │                        │
  │── HTTP 响应 ←───────────┘
```

### 跨端同步流程

```
客户端 A                        Redis                        客户端 B
   │                              │                              │
   │── 播放状态更新 ──→           │                              │
   │                              │                              │
   │                              │── 发布事件 ──→                │
   │                              │                              │
   │                              │                              │── 接收事件
   │                              │                              │── 更新 UI
```

## 架构约束

1. **单向依赖**：Controller → Service → Facade → Mapper，禁止反向依赖
2. **Facade 封装**：RedisSearch、MinIO、第三方接口必须通过 Facade 封装
3. **领域隔离**：Account、Search、Music、Authentication 领域必须独立
4. **DTO/VO/Entity 隔离**：杜绝实体透传前端
5. **统一响应**：所有接口返回 `Result<T>` 格式
6. **全局异常处理**：所有异常通过 `GlobalExceptionHandler` 统一处理
7. **JWT 鉴权**：用户认证使用 BCrypt + JWT