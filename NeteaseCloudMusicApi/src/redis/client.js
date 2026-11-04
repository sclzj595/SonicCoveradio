// ============================================================
// Redis 客户端单例（ioredis）
// ============================================================

const Redis = require('ioredis');
const config = require('../config');

const client = new Redis({
  host: config.redis.host,
  port: config.redis.port,
  password: config.redis.password || undefined,
  db: config.redis.db,
  keyPrefix: config.redis.keyPrefix,
  lazyConnect: false,
  maxRetriesPerRequest: 3,
  enableReadyCheck: true,
});

client.on('connect', () => {
  console.log('[redis] connected', `${config.redis.host}:${config.redis.port}`);
});

client.on('error', (err) => {
  console.error('[redis] error:', err.message);
});

/**
 * 健康检查：PING
 * @returns {Promise<boolean>}
 */
async function isHealthy() {
  try {
    const reply = await client.ping();
    return reply === 'PONG';
  } catch (e) {
    return false;
  }
}

module.exports = {
  client,
  isHealthy,
};
