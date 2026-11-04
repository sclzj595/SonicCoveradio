// ============================================================
// AES-256-GCM 加密工具
//   用于把网易云 Cookie 加密后写入 Redis
//   密钥从环境变量 NETEASE_COOKIE_ENC_KEY 注入
// ============================================================

const crypto = require('crypto');
const config = require('../config');

// AES-256 需要 32 字节密钥，从配置中 sha256 派生（保证长度合规）
const KEY = crypto.createHash('sha256').update(config.cookie.encKey).digest();

/**
 * 加密字符串
 * @param {string} plain
 * @returns {string} base64:iv:ciphertext:tag
 */
function encrypt(plain) {
  if (!plain) return '';
  const iv = crypto.randomBytes(12);
  const cipher = crypto.createCipheriv('aes-256-gcm', KEY, iv);
  const ct = Buffer.concat([cipher.update(plain, 'utf8'), cipher.final()]);
  const tag = cipher.getAuthTag();
  return [iv.toString('base64'), ct.toString('base64'), tag.toString('base64')].join(':');
}

/**
 * 解密字符串
 * @param {string} packed base64:iv:ciphertext:tag
 * @returns {string}
 */
function decrypt(packed) {
  if (!packed) return '';
  const parts = packed.split(':');
  if (parts.length !== 3) return '';
  try {
    const iv = Buffer.from(parts[0], 'base64');
    const ct = Buffer.from(parts[1], 'base64');
    const tag = Buffer.from(parts[2], 'base64');
    const decipher = crypto.createDecipheriv('aes-256-gcm', KEY, iv);
    decipher.setAuthTag(tag);
    const plain = Buffer.concat([decipher.update(ct), decipher.final()]);
    return plain.toString('utf8');
  } catch (e) {
    return '';
  }
}

module.exports = { encrypt, decrypt };
