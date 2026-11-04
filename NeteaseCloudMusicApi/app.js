// ============================================================
// SonicCoveradio Node 网易云代理中间层 · 服务入口
//   - 仅对内网 SpringBoot 开放 7000 端口
//   - 所有接口强制 X-Proxy-Token + X-Platform-User-Id
//   - 统一返回 { code, msg, data, timestamp }
// ============================================================

const express = require('express');
const tls = require('tls');
const config = require('./src/config');
const { client: redisClient, isHealthy: redisHealthy } = require('./src/redis/client');
const { internalToken, requirePlatformUser } = require('./src/middleware/auth');
const rateLimit = require('./src/limit/rateLimiter');
const { ok, fail, CODE } = require('./src/util/response');
const log = require('./src/util/logger').of('app');

// ============================================================
// 合并系统 CA 证书，修复企业网络/代理环境下 TLS 握手失败
//   对标 Mineradio server.js:90-109
// ============================================================
(function applySystemCertificateAuthorities() {
  try {
    if (typeof tls.getCACertificates !== 'function' || typeof tls.setDefaultCACertificates !== 'function') return;
    const bundled = tls.getCACertificates('default') || [];
    const system = tls.getCACertificates('system') || [];
    if (!system.length) return;
    const seen = new Set();
    const merged = [];
    bundled.concat(system).forEach(cert => {
      if (!cert || seen.has(cert)) return;
      seen.add(cert);
      merged.push(cert);
    });
    if (merged.length > bundled.length) {
      tls.setDefaultCACertificates(merged);
      log.info({ bundled: bundled.length, system: system.length, merged: merged.length },
        '[TLS] system CA certificates merged');
    }
  } catch (e) {
    log.warn({ err: e.message }, '[TLS] system CA merge skipped');
  }
})();

const app = express();

// ---------- 全局中间件 ----------
app.use(express.json({ limit: '1mb' }));
app.use(express.urlencoded({ extended: true }));

// 请求日志
app.use((req, _res, next) => {
  req.startedAt = Date.now();
  log.info({ method: req.method, path: req.path, ip: req.ip }, 'req in');
  next();
});

// 健康检查（不需要鉴权）
app.get('/health', async (_req, res) => {
  const redis = await redisHealthy();
  res.status(redis ? 200 : 503).json({
    code: redis ? 200 : 503,
    msg: redis ? 'ok' : 'redis unavailable',
    data: {
      redis,
      uptime: process.uptime(),
      memoryMb: Math.round(process.memoryUsage().rss / 1024 / 1024),
    },
    timestamp: Math.floor(Date.now() / 1000),
  });
});

// ---------- 内部 token 校验（除 /health 外全部要） ----------
app.use((req, res, next) => {
  if (req.path === '/health') return next();
  return internalToken(req, res, next);
});

// ---------- 限流 ----------
app.use(rateLimit.middleware());

// ---------- 路由挂载 ----------
//   二维码登录链路：/qr/* 中部分接口不需要 platformUserId（首次发起扫码时还没绑定）
//   公开搜索接口：/search/public 和 /search/hot/public 不需要 platformUserId（使用全局 cookie）
//   其它接口必须 requirePlatformUser
app.use('/qr', require('./src/controller/qrController')); // 内部按需校验 platformUserId
app.use('/bind', requirePlatformUser, require('./src/controller/bindController'));
app.use('/search', require('./src/controller/searchController')); // 内部按需校验 platformUserId
app.use('/song', requirePlatformUser, require('./src/controller/songController'));
app.use('/lyric', requirePlatformUser, require('./src/controller/lyricController'));
app.use('/playlist', requirePlatformUser, require('./src/controller/playlistController'));
app.use('/recommend', require('./src/controller/recommendController')); // 内部按需校验 platformUserId

// ---------- 404 ----------
app.use((req, res) => {
  res.status(404).json(fail(CODE.NOT_FOUND, `path not found: ${req.method} ${req.path}`));
});

// ---------- 全局错误处理 ----------
// eslint-disable-next-line no-unused-vars
app.use((err, req, res, _next) => {
  const duration = req.startedAt ? Date.now() - req.startedAt : 0;
  log.error({ err: err.message, stack: err.stack, path: req.path, durationMs: duration }, 'unhandled error');

  // 网易云 cookie 相关错误
  if (err.code === 'NETEASE_COOKIE_MISSING') {
    return res.status(401).json(fail(CODE.NETEASE_USER_NOT_BOUND, 'user not bound to netease'));
  }
  if (err.code === 'NETEASE_COOKIE_EXPIRED') {
    return res.status(401).json(fail(CODE.NETEASE_COOKIE_EXPIRED, 'netease cookie expired'));
  }

  res.status(500).json(fail(CODE.INTERNAL_ERROR, err.message || 'internal error'));
});

// ---------- 启动 ----------
const server = app.listen(config.port, config.host, () => {
  log.info(
    { port: config.port, host: config.host, env: config.nodeEnv },
    '========== SonicCoveradio Netease Proxy started =========='
  );
});

// ---------- 优雅关闭 ----------
function shutdown(signal) {
  log.info({ signal }, 'shutting down...');
  server.close(() => {
    redisClient.quit(() => {
      log.info('closed, bye');
      process.exit(0);
    });
  });
  // 兜底 5 秒后强退
  setTimeout(() => process.exit(1), 5000).unref();
}
process.on('SIGTERM', () => shutdown('SIGTERM'));
process.on('SIGINT', () => shutdown('SIGINT'));
process.on('unhandledRejection', (reason) => {
  log.error({ reason: String(reason) }, 'unhandledRejection');
});
process.on('uncaughtException', (err) => {
  log.error({ err: err.message, stack: err.stack }, 'uncaughtException');
  shutdown('uncaughtException');
});

module.exports = { app, server };
