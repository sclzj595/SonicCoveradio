# SonicCoveradio NeteaseCloudMusicApi Proxy

> Node.js 网易云代理中间层（复用 Mineradio NeteaseCloudMusicApi 加密源码）

## 边界声明（重要）

| 项 | 说明 |
|---|---|
| 复用范围 | 仅复用 Mineradio 的网易云 API 加密调用逻辑（`NeteaseCloudMusicApi` npm 包 + 多音质探测 + 二维码三步 + SVIP 判断） |
| 不复用 | Electron / QQ 音乐 / 播客 DJ / 自动更新 / 天气 / 静态资源服务等 Mineradio 杂项 |
| 多用户 | 每个平台用户独立 Redis Key，互不影响 |
| Redis 存储 | `vibemusic:netease:cookie:{platformUserId}` AES-256-GCM 加密，TTL 7 天 |
| 限流 | 单 IP 120/min，单用户 90/min，单用户并发 3 |
| 暴露端口 | 7000（仅对内网 SpringBoot 开放，Nginx 不转发） |

## 启动

```bash
# 开发模式（需先启动 Redis）
cd NeteaseCloudMusicApi
npm install
PROXY_INTERNAL_TOKEN=vibemusic-internal-token-change-me \
REDIS_HOST=127.0.0.1 \
REDIS_PORT=6379 \
REDIS_PASSWORD=redis123 \
npm run dev

# Docker 模式（推荐）
cd ../deploy
docker-compose up -d node-netease-proxy
```

## 环境变量

| 变量 | 默认值 | 说明 |
|---|---|---|
| `PORT` | `7000` | 服务端口 |
| `HOST` | `0.0.0.0` | 监听地址 |
| `REDIS_HOST` | `127.0.0.1` | Redis 地址 |
| `REDIS_PORT` | `6379` | Redis 端口 |
| `REDIS_PASSWORD` | — | Redis 密码 |
| `REDIS_DB` | `0` | Redis db |
| `REDIS_KEY_PREFIX` | `vibemusic:` | Redis key 前缀 |
| `NETEASE_COOKIE_ENC_KEY` | `vibemusic-dev-key-...` | Cookie AES 加密密钥（生产必改） |
| `COOKIE_TTL_SECONDS` | `604800` | Cookie TTL，默认 7 天 |
| `QR_TTL_SECONDS` | `300` | 二维码有效期，5 分钟 |
| `RATE_LIMIT_IP_PER_MIN` | `120` | 单 IP 每分钟请求上限 |
| `RATE_LIMIT_USER_PER_MIN` | `90` | 单用户每分钟请求上限 |
| `RATE_LIMIT_USER_CONCURRENCY` | `3` | 单用户并发上限 |
| `PROXY_INTERNAL_TOKEN` | `vibemusic-internal-...` | SpringBoot 调用本服务必须携带的 token |

## 接口列表

所有接口（除 `/health`）必须携带请求头：
- `X-Proxy-Token: {PROXY_INTERNAL_TOKEN}`
- `X-Platform-User-Id: {平台用户 ID}`（除 `/qr/key`、`/qr/create`）

### 健康检查
| 方法 | 路径 | 说明 |
|---|---|---|
| GET | `/health` | Redis 健康检查 + 内存占用 |

### 网易云扫码登录
| 方法 | 路径 | 说明 |
|---|---|---|
| POST | `/qr/key` | 生成二维码 unikey，body: `{platformUserId}` |
| GET | `/qr/create?platformUserId=xxx` | 生成二维码图片，返回 `{unikey, qrUrl, qrImg}` |
| GET | `/qr/check?platformUserId=xxx` | 轮询扫码状态（801/802/803/800），803 自动保存 Cookie |

### 绑定状态 / 解绑
| 方法 | 路径 | 说明 |
|---|---|---|
| GET | `/bind/status` | 查询当前用户绑定状态 + 主动校验 Cookie |
| POST | `/bind/unbind` | 解绑（调用网易云 logout + 删 Redis） |

### 搜索
| 方法 | 路径 | 说明 |
|---|---|---|
| GET | `/search?keywords=xxx&limit=20` | 站内搜索歌曲 |

### 歌曲 / 歌词
| 方法 | 路径 | 说明 |
|---|---|---|
| GET | `/song/url?id=xxx&quality=exhigh` | 解析播放地址（多音质探测 + SVIP 过滤 + 试听兜底） |
| GET | `/lyric?id=xxx` | 获取歌词（优先 yrc 逐字，回退 lrc） |

### 歌单
| 方法 | 路径 | 说明 |
|---|---|---|
| GET | `/playlist/user` | 获取已绑定用户全部歌单 |
| GET | `/playlist/tracks?id=xxx` | 获取某歌单的全部曲目（最多 500） |

## 统一返回格式

```json
{
  "code": 200,
  "msg": "success",
  "data": {},
  "timestamp": 1788666666
}
```

## Redis Key 规划

| Key | 类型 | TTL | 说明 |
|---|---|---|---|
| `vibemusic:netease:cookie:{platformUserId}` | string | 7 天 | AES 加密的网易云 Cookie |
| `vibemusic:netease:bind:{platformUserId}` | hash | 7 天 | 绑定元信息（neteaseUid / nickname / avatar / vipLevel） |
| `vibemusic:netease:qr:{platformUserId}` | hash | 5 分钟 | 二维码扫码临时状态 |
| `vibemusic:rl:ip:{ip}:{minuteBucket}` | string | 60s | IP 限流计数器 |
| `vibemusic:rl:user:{platformUserId}:{minuteBucket}` | string | 60s | 用户限流计数器 |
| `vibemusic:rl:conc:{platformUserId}` | string | 30s | 用户并发信号量 |

## 相对 Mineradio 的关键改造

1. **多用户 Cookie 隔离**：原版 `let userCookie = ''` 全局单例 → 按 `platformUserId` 从 Redis 取
2. **Redis 集中存储**：原版本地 `.cookie` 文件 → Redis Hash，AES-256-GCM 加密，TTL 7 天
3. **限流**：原版无限流 → IP/用户分钟级计数 + 用户并发信号量
4. **接口瘦身**：原版 4200 行 → 仅保留 6 个核心接口
5. **统一返回格式**：`{code, msg, data, timestamp}`
6. **Docker 化**：独立容器，仅对内网开放

## 不动的部分（核心约束）

- 网易云 API 加密逻辑（crypto.js / request 封装）：完全保留，不重写
- 二维码三步链路（login_qr_key / login_qr_create / login_qr_check）：复用 Mineradio 兜底重试逻辑
- 多音质探测（song_url_v1 + song_url）：复用 QUALITY_CANDIDATES 候选
- SVIP 权限判断：复用 normalizeLoginInfo
- 歌词优先级（lyric_new → lyric）：复用
