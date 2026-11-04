// ============================================================
// 限流（基于 Redis INCR + EXPIRE）
//   - 单 IP 每分钟请求上限：默认 120
//   - 单用户每分钟请求上限：默认 90
//   - 单用户并发上限：默认 3（信号量）
// 防止网易云风控封禁
// ============================================================

const { client } = require('../redis/client');
const config = require('../config');
const { fail, CODE } = require('../util/response');
const log = require('../util/logger').of('limit');

const IP_KEY_PREFIX = 'rl:ip:';
const USER_KEY_PREFIX = 'rl:user:';
const USER_CONCURRENCY_PREFIX = 'rl:conc:';

// Lua 脚本：原子化 INCR + EXPIRE，避免进程在两条命令之间崩溃导致 key 永久存在
const BUCKET_LUA = `
local current = redis.call('INCR', KEYS[1])
if current == 1 then
  redis.call('EXPIRE', KEYS[1], tonumber(ARGV[1]))
end
return current
`;

/**
 * 分钟级计数限流
 * @param {string} keyPrefix
 * @param {string} identity
 * @param {number} maxPerMin
 * @returns {Promise<{allowed: boolean, current: number, max: number}>}
 */
async function checkMinuteBucket(keyPrefix, identity, maxPerMin) {
  const now = Math.floor(Date.now() / 1000);
  const bucketKey = `${keyPrefix}${identity}:${Math.floor(now / 60)}`;
  const ttl = 60 - (now % 60) + 1;
  const current = await client.eval(BUCKET_LUA, 1, bucketKey, ttl);
  return { allowed: current <= maxPerMin, current, max: maxPerMin };
}

/**
 * 用户并发信号量（INCR / DECR）
 *   并发超过 3 直接拒绝
 */
async function acquireUserSlot(platformUserId) {
  const key = `${USER_CONCURRENCY_PREFIX}${platformUserId}`;
  const current = await client.incr(key);
  if (current === 1) {
    await client.expire(key, 30); // 兜底：30 秒内未释放自动过期
  }
  if (current > config.rateLimit.userConcurrency) {
    await client.decr(key);
    return false;
  }
  return true;
}

async function releaseUserSlot(platformUserId) {
  const key = `${USER_CONCURRENCY_PREFIX}${platformUserId}`;
  const current = await client.decr(key);
  if (current < 0) {
    // 防止计数器漂移
    await client.set(key, 0);
  }
}

/**
 * Express 中间件：IP + 用户双重限流
 *   - 必须在 requirePlatformUser 之后调用
 *   - 超限返回 429 + NETEASE_RATE_LIMITED
 */
function middleware() {
  return async (req, res, next) => {
    try {
      const ip = req.ip || req.socket.remoteAddress || 'unknown';
      const ipCheck = await checkMinuteBucket(IP_KEY_PREFIX, ip, config.rateLimit.ipPerMin);
      if (!ipCheck.allowed) {
        log.warn({ ip, current: ipCheck.current, max: ipCheck.max }, 'IP rate limited');
        return res.status(429).json(fail(CODE.RATE_LIMITED, 'IP rate limited', { retryAfter: 60 }));
      }

      if (req.platformUserId) {
        const userCheck = await checkMinuteBucket(USER_KEY_PREFIX, req.platformUserId, config.rateLimit.userPerMin);
        if (!userCheck.allowed) {
          log.warn({ platformUserId: req.platformUserId, current: userCheck.current, max: userCheck.max }, 'user rate limited');
          return res.status(429).json(fail(CODE.RATE_LIMITED, 'user rate limited', { retryAfter: 60 }));
        }
      }
      next();
    } catch (err) {
      log.error({ err: err.message }, 'rate limit middleware error');
      next();
    }
  };
}

module.exports = {
  middleware,
  checkMinuteBucket,
  acquireUserSlot,
  releaseUserSlot,
};
