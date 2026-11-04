// ============================================================
// SonicCoveradio Node 网易云代理中间层 · 配置中心
//   所有可变参数全部走环境变量，代码不写死
// ============================================================

const required = (key, fallback) => {
  const v = process.env[key];
  if (v !== undefined && v !== '') return v;
  if (fallback !== undefined) return fallback;
  throw new Error(`[config] missing env: ${key}`);
};

const num = (key, fallback) => Number(required(key, fallback));

module.exports = {
  // ---------- 服务 ----------
  port: num('PORT', 7000),
  host: required('HOST', '0.0.0.0'),
  nodeEnv: required('NODE_ENV', 'development'),

  // ---------- Redis ----------
  redis: {
    host: required('REDIS_HOST', '127.0.0.1'),
    port: num('REDIS_PORT', 6379),
    password: required('REDIS_PASSWORD', ''),
    db: num('REDIS_DB', 0),
    keyPrefix: required('REDIS_KEY_PREFIX', 'vibemusic:'),
  },

  // ---------- 网易云会话 ----------
  cookie: {
    ttlSeconds: num('COOKIE_TTL_SECONDS', 7 * 24 * 3600), // 默认 7 天
    encKey: required('NETEASE_COOKIE_ENC_KEY', 'vibemusic-dev-key-change-in-prod-32b'),
  },

  // ---------- 二维码 ----------
  qr: {
    ttlSeconds: num('QR_TTL_SECONDS', 5 * 60), // 二维码有效期 5 分钟
    pollIntervalMs: num('QR_POLL_INTERVAL_MS', 1500),
  },

  // ---------- 限流 ----------
  rateLimit: {
    ipPerMin: num('RATE_LIMIT_IP_PER_MIN', 120),
    userPerMin: num('RATE_LIMIT_USER_PER_MIN', 90),
    userConcurrency: num('RATE_LIMIT_USER_CONCURRENCY', 3),
  },

  // ---------- 网易云音质候选 ----------
  //   复用 Mineradio NETEASE_QUALITY_CANDIDATES，不修改
  qualityCandidates: [
    { level: 'jymaster', br: 1999000, label: '超清母带',     svip: true  },
    { level: 'dolby',    br: 1999000, label: 'Dolby Atmos',  svip: true  },
    { level: 'jyeffect', br: 1330000, label: '高清环绕',     svip: true  },
    { level: 'lossless', br: 999000,  label: '无损',         svip: true  },
    { level: 'hires',    br: 999000,  label: 'Hi-Res',       svip: true  },
    { level: 'exhigh',   br: 320000,  label: '极高 320',     svip: false },
    { level: 'higher',   br: 192000,  label: '较高 192',     svip: false },
    { level: 'standard', br: 128000,  label: '标准 128',     svip: false },
  ],

  // ---------- 内部鉴权 ----------
  //   SpringBoot 调用本服务时必须携带 X-Proxy-Token
  internalToken: required('PROXY_INTERNAL_TOKEN', 'vibemusic-internal-token-change-me'),

  // ---------- 日志 ----------
  log: {
    level: required('LOG_LEVEL', 'info'),
  },
};
