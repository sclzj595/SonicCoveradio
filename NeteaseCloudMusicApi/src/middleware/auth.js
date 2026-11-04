// ============================================================
// 鉴权中间件
//   - 内部调用鉴权：X-Proxy-Token
//   - 多用户标识：X-Platform-User-Id（必填，对应 SpringBoot user.id）
// ============================================================

const config = require('../config');
const { fail, CODE } = require('../util/response');
const log = require('../util/logger').of('middleware:auth');

/**
 * 内部调用 token 校验
 *   SpringBoot 调用本服务时必须携带 X-Proxy-Token
 */
function internalToken(req, res, next) {
  const token = req.headers['x-proxy-token'];
  if (!token || token !== config.internalToken) {
    log.warn({ ip: req.ip, token: token ? '***' : '' }, 'invalid internal token');
    return res.status(401).json(fail(CODE.UNAUTHORIZED, 'invalid internal token'));
  }
  next();
}

/**
 * 平台用户 ID 注入
 *   除了 /qr/key（生成二维码不需要绑定）和 /health 外，所有接口都要求
 */
function requirePlatformUser(req, res, next) {
  const pid = req.headers['x-platform-user-id'] || req.query.platformUserId;
  if (!pid) {
    return res.status(400).json(fail(CODE.BAD_REQUEST, 'missing X-Platform-User-Id header'));
  }
  req.platformUserId = String(pid);
  next();
}

module.exports = {
  internalToken,
  requirePlatformUser,
};
