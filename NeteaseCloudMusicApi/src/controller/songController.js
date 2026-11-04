// ============================================================
// Controller: 网易云歌曲播放地址
//   GET /song/url?id=xxx&quality=exhigh
//   ★ 全局 7 秒超时（SpringBoot OkHttp 默认 ~8s，必须此前返回）
// ============================================================

const express = require('express');
const netease = require('../api/netease');
const { ok, fail, CODE } = require('../util/response');
const log = require('../util/logger').of('ctrl:song');

const router = express.Router();

/** Promise 超时包装 */
function withTimeout(promise, ms, label) {
  return Promise.race([
    promise,
    new Promise((_, reject) =>
      setTimeout(() => reject(new Error(`timeout: ${label} exceeded ${ms}ms`)), ms)
    ),
  ]);
}

router.get('/url', async (req, res, next) => {
  try {
    const songId = req.query.id;
    const quality = req.query.quality || '';
    if (!songId) {
      return res.json(fail(CODE.BAD_REQUEST, 'missing song id'));
    }
    const t0 = Date.now();
    const result = await withTimeout(
      netease.withCookie(req.platformUserId, async (cookie) => {
        const loginInfo = await netease.getLoginInfo(cookie);
        return netease.resolveSongUrl(songId, loginInfo, cookie, quality);
      }),
      25000, 'song/url total'  // 全局 25 秒兜底
    );
    log.info({ songId, totalMs: Date.now() - t0 }, 'song/url ok');
    res.json(ok(result));
  } catch (err) {
    if (err.code === 'NETEASE_COOKIE_MISSING') {
      return res.status(401).json(fail(CODE.NETEASE_USER_NOT_BOUND, 'user not bound to netease'));
    }
    const totalMs = req.startedAt ? Date.now() - req.startedAt : -1;
    log.error({ err: err.message, totalMs }, 'song/url failed');
    res.json(fail(CODE.NETEASE_API_ERROR, err.message || 'song url fetch timeout'));
  }
});

module.exports = router;
