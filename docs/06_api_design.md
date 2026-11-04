# SonicCoveradio API 设计

## 概述

本文档定义了 SonicCoveradio 的 API 设计原则、统一响应格式和接口规范。

---

## 统一响应格式

### 成功响应

```json
{
    "code": 200,
    "msg": "success",
    "data": {},
    "timestamp": 1788666666
}
```

### 失败响应

```json
{
    "code": 1001,
    "msg": "用户不存在",
    "data": null,
    "timestamp": 1788666666
}
```

### 响应字段说明

| 字段 | 类型 | 说明 |
|------|------|------|
| `code` | int | 业务码，200 表示成功，其他表示失败 |
| `msg` | string | 响应消息 |
| `data` | any | 响应数据，成功时返回业务数据，失败时可为 null |
| `timestamp` | long | 时间戳（秒） |

---

## 业务码约定

### 1xxx —— 账号 / 鉴权

| 业务码 | 描述 |
|--------|------|
| 1001 | 用户不存在 |
| 1002 | 密码错误 |
| 1003 | 账号已禁用 |
| 1004 | Token 失效 |
| 1005 | 未登录 |
| 1006 | 用户名已存在 |
| 1007 | 验证码错误 |

### 2xxx —— 音乐 / 播放

| 业务码 | 描述 |
|--------|------|
| 2001 | 音乐不存在 |
| 2002 | 播放链接获取失败 |
| 2003 | 歌词获取失败 |

### 3xxx —— 歌单 / 收藏 / 历史

| 业务码 | 描述 |
|--------|------|
| 3001 | 歌单不存在 |
| 3002 | 已收藏 |
| 3003 | 未收藏 |

### 4xxx —— 网易云代理

| 业务码 | 描述 |
|--------|------|
| 4001 | 网易云未登录 |
| 4002 | 网易云登录已过期 |
| 4003 | 扫码超时 |
| 4004 | 二维码会话过期 |
| 4005 | 网易云绑定失败 |

---

## API 路由规范

### 路由前缀

| 前缀 | 说明 |
|------|------|
| `/api/web/` | Web 前端接口 |
| `/api/qt/` | Qt 桌面客户端接口 |
| `/api/mini/` | 微信小程序接口 |
| `/api/common/` | 通用接口（多端共享） |

### 版本控制

当前版本：`v1`（通过 `application.yml` 配置 `context-path: /api`）

---

## 认证机制

### JWT Token

- **Header**: `Authorization`
- **格式**: `Bearer <token>`
- **有效期**: 2 小时（access token）
- **刷新机制**: 使用 refresh token 刷新

### 终端识别

- **Header**: `Terminal-Type`
- **有效值**: `web`, `qt`, `mini`

---

## 核心 API 接口

### 认证接口

#### POST /api/web/auth/login

**描述**: 用户登录

**请求体**:

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `username` | string | 是 | 用户名 |
| `password` | string | 是 | 密码 |

**成功响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `accessToken` | string | 访问令牌 |
| `refreshToken` | string | 刷新令牌 |
| `user` | UserProfileVO | 用户信息 |

#### POST /api/web/auth/register

**描述**: 用户注册

**请求体**:

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `username` | string | 是 | 用户名 |
| `password` | string | 是 | 密码 |
| `email` | string | 否 | 邮箱 |
| `captcha` | string | 否 | 验证码 |

#### GET /api/web/auth/captcha

**描述**: 获取验证码

**响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | string | 验证码 ID |
| `image` | string | Base64 编码的验证码图片 |

---

### 音乐接口

#### GET /api/web/music/{id}

**描述**: 获取音乐详情

**路径参数**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | string | 音乐 ID |

**成功响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | string | 音乐 ID |
| `title` | string | 歌曲标题 |
| `artist` | string | 歌手 |
| `album` | string | 专辑 |
| `duration` | int | 时长（秒） |
| `coverUrl` | string | 封面 URL |
| `lyricUrl` | string | 歌词 URL |

#### GET /api/web/music/{id}/play-url

**描述**: 获取播放链接

**路径参数**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | string | 音乐 ID |

**成功响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `url` | string | 播放链接 |
| `quality` | string | 音质（high/medium/low） |

#### GET /api/web/music/{id}/lyric

**描述**: 获取歌词

**路径参数**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | string | 音乐 ID |

**成功响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | string | 音乐 ID |
| `lyric` | string | 歌词内容（LRC 格式） |

---

### 歌单接口

#### GET /api/web/playlist

**描述**: 获取用户歌单列表

**请求参数**:

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `page` | int | 否 | 页码，默认 1 |
| `size` | int | 否 | 每页数量，默认 20 |

**成功响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `list` | array | 歌单列表 |
| `total` | int | 总数 |

#### GET /api/web/playlist/{id}

**描述**: 获取歌单详情

**路径参数**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | long | 歌单 ID |

**成功响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | long | 歌单 ID |
| `name` | string | 歌单名称 |
| `description` | string | 描述 |
| `coverUrl` | string | 封面 URL |
| `musicList` | array | 歌曲列表 |
| `createdAt` | string | 创建时间 |
| `updatedAt` | string | 更新时间 |

#### POST /api/web/playlist

**描述**: 创建歌单

**请求体**:

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `name` | string | 是 | 歌单名称 |
| `description` | string | 否 | 描述 |

#### DELETE /api/web/playlist/{id}

**描述**: 删除歌单

**路径参数**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | long | 歌单 ID |

#### POST /api/web/playlist/{id}/music

**描述**: 添加歌曲到歌单

**路径参数**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | long | 歌单 ID |

**请求体**:

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `musicId` | string | 是 | 音乐 ID |

#### DELETE /api/web/playlist/{id}/music/{musicId}

**描述**: 从歌单移除歌曲

**路径参数**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `id` | long | 歌单 ID |
| `musicId` | string | 音乐 ID |

---

### 搜索接口

#### GET /api/web/search

**描述**: 搜索音乐

**请求参数**:

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `keyword` | string | 是 | 搜索关键词 |
| `page` | int | 否 | 页码，默认 1 |
| `size` | int | 否 | 每页数量，默认 20 |

**成功响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `list` | array | 搜索结果列表 |
| `total` | int | 总数 |

#### GET /api/web/search/history

**描述**: 获取搜索历史

**成功响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `list` | array | 搜索历史列表 |

#### DELETE /api/web/search/history

**描述**: 清空搜索历史

---

### 收藏接口

#### POST /api/web/like/{musicId}

**描述**: 收藏歌曲

**路径参数**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `musicId` | string | 音乐 ID |

#### DELETE /api/web/like/{musicId}

**描述**: 取消收藏

**路径参数**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `musicId` | string | 音乐 ID |

#### GET /api/web/like

**描述**: 获取收藏列表

**请求参数**:

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `page` | int | 否 | 页码，默认 1 |
| `size` | int | 否 | 每页数量，默认 20 |

---

### 历史接口

#### GET /api/web/history

**描述**: 获取播放历史

**请求参数**:

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `page` | int | 否 | 页码，默认 1 |
| `size` | int | 否 | 每页数量，默认 20 |

#### DELETE /api/web/history/{musicId}

**描述**: 删除播放记录

**路径参数**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `musicId` | string | 音乐 ID |

#### DELETE /api/web/history

**描述**: 清空播放历史

---

### 网易云代理接口

#### GET /api/common/netease/qr

**描述**: 获取网易云扫码登录二维码

**成功响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `qrUrl` | string | 二维码 URL |
| `qrKey` | string | 二维码 Key |

#### GET /api/common/netease/qr/check

**描述**: 检查扫码状态

**请求参数**:

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `key` | string | 是 | 二维码 Key |

**成功响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `status` | string | 状态（waiting/scanned/logged） |
| `cookies` | string | 登录成功后的 cookies（Base64 编码） |

#### POST /api/common/netease/bind

**描述**: 绑定网易云账号

**请求体**:

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `cookies` | string | 是 | 网易云 cookies（Base64 编码） |

---

### 跨端同步接口

#### POST /api/sync/push

**描述**: 上报本地播放状态到服务端（Redis Hash, TTL 24h）

**请求体**:

| 字段 | 类型 | 必填 | 说明 |
|------|------|------|------|
| `musicId` | long | 是 | 音乐 ID |
| `currentTime` | double | 是 | 当前播放进度（秒） |
| `isPlaying` | boolean | 是 | 是否正在播放 |
| `playMode` | string | 否 | 播放模式（sequential/repeat_one/repeat_all/shuffle） |
| `deviceId` | string | 是 | 设备唯一标识 |
| `deviceName` | string | 否 | 设备名称（展示用） |

#### GET /api/sync/poll

**描述**: 拉取远端播放状态（用于跨端续播，轮询间隔 ≤ 5s）

**请求头**: `Authorization: Bearer <token>`（通过 JWT 自动填充 userId）

**成功响应**:

| 字段 | 类型 | 说明 |
|------|------|------|
| `musicId` | string | 音乐 ID |
| `currentTime` | string | 当前进度（秒，字符串格式） |
| `isPlaying` | string | 播放状态（"true"/"false"） |
| `playMode` | string | 播放模式 |
| `deviceId` | string | 上报设备 ID |
| `deviceName` | string | 上报设备名称 |
| `timestamp` | string | 更新时间戳（Unix 秒） |

**续播流程**:
```
设备A push → Redis(key=playsync:{userId}) → 设备B poll → 获取 musicId/currentTime
→ GET /music/{id} 获取歌曲详情 → playSong() → seekTo(进度) → togglePlay() 匹配播放状态
```

**注意**: poll 时会自动跳过同 deviceId 的状态，避免自己推的自己拉。

#### GET /api/sync/config

**描述**: 获取用户同步项开关配置

**请求头**: `Authorization: Bearer <token>`

#### PUT /api/sync/config

**描述**: 更新用户同步项开关配置

**请求体**: Map<String, Object>（按需传 syncEnabled/syncPlaylist 等字段）

---

## API 设计原则

### RESTful 风格

- 使用 HTTP 方法表示操作类型
- 使用名词表示资源
- 路径使用 kebab-case

### 幂等性

- GET: 幂等（可重复调用）
- POST: 非幂等（创建资源）
- PUT: 幂等（更新资源）
- DELETE: 幂等（删除资源）

### 参数校验

- 使用 `@Valid` 注解进行参数校验
- 自定义校验器处理复杂业务规则

### 限流

- 对高频接口进行限流
- 使用 RateLimiter 实现

---

## API 审查清单

- ☑ 所有接口返回统一的 `Result<T>` 格式
- ☑ 使用正确的 HTTP 方法
- ☑ 路由命名规范
- ☑ 参数校验完善
- ☑ 业务码约定明确
- ☑ 有适当的错误信息
- ☑ 认证机制正确
- ☑ 接口文档完整
- ☑ 响应格式一致
- ☑ 考虑了限流和安全性