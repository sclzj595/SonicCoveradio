// ============================================================
// Controller: 绑定状态查询 & 解绑
//   GET  /bind/status         查询当前用户是否已绑定网易云
//   POST /bind/unbind         解绑（清除 Redis cookie + 元信息）
// ============================================================

const express = require('express');
const cookieStore = require('../session/cookieStore');
const netease = require('../api/netease');
const { ok, fail, CODE } = require('../util/response');
const log = require('../util/logger').of('ctrl:bind');

const router = express.Router();

/**
 * 查询绑定状态 + 主动校验 cookie 是否仍然有效
 */
router.get('/status', async (req, res, next) => {
  try {
    const bound = await cookieStore.isBound(req.platformUserId);
    if (!bound) {
      return res.json(ok({ bound: false }));
    }
    const bindInfo = await cookieStore.getBindInfo(req.platformUserId);
    // 主动校验 cookie 是否仍然有效
    const cookie = await cookieStore.load(req.platformUserId);
    const loginInfo = cookie ? await netease.getLoginInfo(cookie) : { loggedIn: false };
    if (!loginInfo.loggedIn) {
      // cookie 已失效，自动清理
      await cookieStore.remove(req.platformUserId);
      return res.json(ok({ bound: false, expired: true }));
    }
    res.json(ok({
      bound: true,
      expired: false,
      ...bindInfo,
      ...loginInfo,
    }));
  } catch (err) {
    log.error({ err: err.message }, 'bind/status failed');
    next(err);
  }
});

/**
 * 解绑：调用网易云 logout + 删 Redis
 */
router.post('/unbind', async (req, res, next) => {
  try {
    const cookie = await cookieStore.load(req.platformUserId);
    if (cookie) {
      await netease.logoutNetease(cookie);
    }
    await cookieStore.remove(req.platformUserId);
    res.json(ok({ unbound: true }));
  } catch (err) {
    log.error({ err: err.message }, 'unbind failed');
    next(err);
  }
});

module.exports = router;
