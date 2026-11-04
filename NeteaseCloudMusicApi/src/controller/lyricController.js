// ============================================================
// Controller: 网易云歌词
//   GET /lyric?id=xxx
//   单首响应 ≤ 200ms（需求 1.3.6）
// ============================================================

const express = require('express');
const netease = require('../api/netease');
const { ok, fail, CODE } = require('../util/response');
const log = require('../util/logger').of('ctrl:lyric');

const router = express.Router();

router.get('/', async (req, res, next) => {
  try {
    const songId = req.query.id;
    if (!songId) {
      return res.json(fail(CODE.BAD_REQUEST, 'missing song id'));
    }
    const lyric = await netease.withCookie(req.platformUserId, (cookie) =>
      netease.fetchLyric(songId, cookie)
    );
    res.json(ok(lyric));
  } catch (err) {
    if (err.code === 'NETEASE_COOKIE_MISSING') {
      return res.status(401).json(fail(CODE.NETEASE_USER_NOT_BOUND, 'user not bound to netease'));
    }
    log.error({ err: err.message }, 'lyric failed');
    next(err);
  }
});

module.exports = router;
