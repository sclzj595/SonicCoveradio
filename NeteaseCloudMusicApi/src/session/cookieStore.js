// ============================================================
// 多用户网易云 Cookie 会话存储
//   - Redis Hash 集中存储（key: netease:cookie:{platformUserId}）
//   - AES-256-GCM 加密落盘
//   - 7 天 TTL 自动过期
//   - 与 Mineradio 原版单用户 .cookie 文件模型完全不同
// ============================================================

const { client } = require('../redis/client');
const config = require('../config');
const { encrypt, decrypt } = require('../util/crypto');
const { normalizeCookieHeader, isValidNeteaseCookie } = require('../util/cookie');
const log = require('../util/logger').of('session:cookie');

const KEY_PREFIX = 'netease:cookie:'; // 最终 redis key = vibemusic:netease:cookie:{userId}（带全局 prefix）
const BIND_KEY_PREFIX = 'netease:bind:'; // 网易云绑定元信息

/**
 * 构造某个平台用户的 cookie Redis key
 * @param {string|number} platformUserId
 */
function cookieKey(platformUserId) {
  return `${KEY_PREFIX}${platformUserId}`;
}

function bindKey(platformUserId) {
  return `${BIND_KEY_PREFIX}${platformUserId}`;
}

/**
 * 保存某个平台用户的网易云 Cookie（自动加密 + 设置 TTL）
 * @param {string|number} platformUserId
 * @param {string} rawCookie 原始 cookie 字符串 / set-cookie 数组 / 对象
 * @param {object} meta 附加绑定元信息 { neteaseUid, nickname, avatar, vipLevel }
 */
async function save(platformUserId, rawCookie, meta = {}) {
  const cookie = normalizeCookieHeader(rawCookie);
  if (!isValidNeteaseCookie(cookie)) {
    throw new Error('INVALID_NETEASE_COOKIE: missing MUSIC_U');
  }
  const enc = encrypt(cookie);
  const k = cookieKey(platformUserId);
  const bk = bindKey(platformUserId);

  const pipeline = client.multi();
  pipeline.set(k, enc, 'EX', config.cookie.ttlSeconds);
  if (meta && Object.keys(meta).length) {
    pipeline.hset(bk, {
      platformUserId: String(platformUserId),
      neteaseUid: String(meta.neteaseUid || ''),
      nickname: String(meta.nickname || ''),
      avatar: String(meta.avatar || ''),
      vipLevel: String(meta.vipLevel || 'none'),
      boundAt: String(Date.now()),
    });
    pipeline.expire(bk, config.cookie.ttlSeconds);
  }
  await pipeline.exec();
  log.info({ platformUserId, neteaseUid: meta.neteaseUid }, 'cookie saved');
}

/**
 * 读取某个平台用户的网易云 Cookie（解密）
 * @param {string|number} platformUserId
 * @returns {Promise<string>} cookie 字符串；不存在返回 ''
 */
async function load(platformUserId) {
  const k = cookieKey(platformUserId);
  const enc = await client.get(k);
  if (!enc) return '';
  const cookie = decrypt(enc);
  if (!cookie) {
    log.warn({ platformUserId }, 'cookie decrypt failed, clearing');
    await client.del(k);
    return '';
  }
  return cookie;
}

/**
 * 删除某个平台用户的 Cookie（解绑时调用）
 */
async function remove(platformUserId) {
  await client.del([cookieKey(platformUserId), bindKey(platformUserId)]);
  log.info({ platformUserId }, 'cookie removed');
}

/**
 * 读取绑定元信息
 */
async function getBindInfo(platformUserId) {
  const bk = bindKey(platformUserId);
  const obj = await client.hgetall(bk);
  if (!obj || !obj.platformUserId) return null;
  return {
    platformUserId: obj.platformUserId,
    neteaseUid: obj.neteaseUid || '',
    nickname: obj.nickname || '',
    avatar: obj.avatar || '',
    vipLevel: obj.vipLevel || 'none',
    boundAt: Number(obj.boundAt) || 0,
  };
}

/**
 * 续期：每次成功调用网易云 API 都续期 7 天
 *   —— 用户活跃则 Cookie 长期有效，不活跃 7 天自动过期
 */
async function renew(platformUserId) {
  const k = cookieKey(platformUserId);
  const bk = bindKey(platformUserId);
  await client.expire(k, config.cookie.ttlSeconds);
  await client.expire(bk, config.cookie.ttlSeconds);
}

/**
 * 检查是否已绑定
 */
async function isBound(platformUserId) {
  const k = cookieKey(platformUserId);
  const exists = await client.exists(k);
  return exists > 0;
}

module.exports = {
  save,
  load,
  remove,
  renew,
  isBound,
  getBindInfo,
  cookieKey,
};
