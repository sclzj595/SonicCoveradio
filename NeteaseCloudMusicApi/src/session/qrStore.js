// ============================================================
// 网易云扫码二维码临时状态缓存
//   - key: netease:qr:{platformUserId}
//   - 字段: { unikey, qrUrl, qrImg, status, createdAt, neteaseUid }
//   - TTL 5 分钟（二维码过期时间）
//   - 支持跨端协作：Web 发起扫码 → 小程序 / Qt 可查询同一状态
// ============================================================

const { client } = require('../redis/client');
const config = require('../config');
const log = require('../util/logger').of('session:qr');

const KEY_PREFIX = 'netease:qr:';

function qrKey(platformUserId) {
  return `${KEY_PREFIX}${platformUserId}`;
}

/**
 * 缓存二维码临时状态
 * @param {string|number} platformUserId
 * @param {object} payload { unikey, qrUrl, qrImg }
 */
async function save(platformUserId, payload) {
  const k = qrKey(platformUserId);
  await client.hset(k, {
    unikey: payload.unikey || '',
    qrUrl: payload.qrUrl || '',
    qrImg: payload.qrImg || '',
    status: '801', // 801 等待扫码
    createdAt: String(Date.now()),
  });
  await client.expire(k, config.qr.ttlSeconds);
  log.info({ platformUserId, unikey: payload.unikey }, 'qr saved');
}

/**
 * 读取二维码状态
 */
async function load(platformUserId) {
  const k = qrKey(platformUserId);
  const obj = await client.hgetall(k);
  if (!obj || !obj.unikey) return null;
  return {
    unikey: obj.unikey,
    qrUrl: obj.qrUrl || '',
    qrImg: obj.qrImg || '',
    status: obj.status || '801',
    createdAt: Number(obj.createdAt) || 0,
    neteaseUid: obj.neteaseUid || '',
    nickname: obj.nickname || '',
    avatar: obj.avatar || '',
  };
}

/**
 * 更新扫码状态
 * @param {string|number} platformUserId
 * @param {object} patch { status, neteaseUid?, nickname?, avatar? }
 */
async function patch(platformUserId, patch) {
  const k = qrKey(platformUserId);
  const updates = {};
  if (patch.status) updates.status = String(patch.status);
  if (patch.neteaseUid) updates.neteaseUid = String(patch.neteaseUid);
  if (patch.nickname) updates.nickname = patch.nickname;
  if (patch.avatar) updates.avatar = patch.avatar;
  if (!Object.keys(updates).length) return;
  await client.hset(k, updates);
  // 状态变化时续期 5 分钟，保证用户有足够时间完成确认
  if (patch.status === '802' || patch.status === '803') {
    await client.expire(k, config.qr.ttlSeconds);
  }
}

/**
 * 删除二维码状态（登录完成 / 用户取消）
 */
async function remove(platformUserId) {
  await client.del(qrKey(platformUserId));
}

module.exports = {
  save,
  load,
  patch,
  remove,
  qrKey,
};
