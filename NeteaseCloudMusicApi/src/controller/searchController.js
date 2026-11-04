// ============================================================
// Controller: 网易云歌曲搜索
//   GET /search?keywords=xxx&limit=20
// ============================================================

const express = require('express');
const netease = require('../api/netease');
const { ok, fail, CODE } = require('../util/response');
const log = require('../util/logger').of('ctrl:search');

const router = express.Router();

router.get('/', async (req, res, next) => {
  try {
    const pid = req.headers['x-platform-user-id'] || req.query.platformUserId;
    if (!pid) {
      return res.status(400).json(fail(CODE.BAD_REQUEST, 'missing X-Platform-User-Id header'));
    }
    const keywords = req.query.keywords || '';
    const limit = Math.max(1, Math.min(100, parseInt(req.query.limit || '20', 10)));
    if (!keywords) {
      return res.json(fail(CODE.BAD_REQUEST, 'missing keywords'));
    }
    const songs = await netease.withCookie(pid, (cookie) =>
      netease.searchSongs(keywords, limit, cookie)
    );
    res.json(ok({ songs, total: songs.length }));
  } catch (err) {
    if (err.code === 'NETEASE_COOKIE_MISSING') {
      return res.status(401).json(fail(CODE.NETEASE_USER_NOT_BOUND, 'user not bound to netease'));
    }
    log.error({ err: err.message }, 'search failed');
    next(err);
  }
});

router.get('/hot', async (req, res, next) => {
  try {
    const pid = req.headers['x-platform-user-id'] || req.query.platformUserId;
    if (!pid) {
      return res.status(400).json(fail(CODE.BAD_REQUEST, 'missing X-Platform-User-Id header'));
    }
    const hotList = await netease.withCookie(pid, (cookie) =>
      netease.fetchHotSearch(cookie)
    );
    res.json(ok(hotList));
  } catch (err) {
    if (err.code === 'NETEASE_COOKIE_MISSING') {
      return res.status(401).json(fail(CODE.NETEASE_USER_NOT_BOUND, 'user not bound to netease'));
    }
    log.error({ err: err.message }, 'hot search failed');
    next(err);
  }
});

router.get('/public', async (req, res, next) => {
  try {
    const keywords = req.query.keywords || '';
    const limit = Math.max(1, Math.min(100, parseInt(req.query.limit || '20', 10)));
    if (!keywords) {
      return res.json(fail(CODE.BAD_REQUEST, 'missing keywords'));
    }
    const songs = await netease.searchSongsPublic(keywords, limit);
    res.json(ok({ songs, total: songs.length }));
  } catch (err) {
    log.error({ err: err.message }, 'public search failed');
    next(err);
  }
});

router.get('/hot/public', async (req, res, next) => {
  try {
    const hotList = await netease.fetchHotSearchPublic();
    res.json(ok(hotList));
  } catch (err) {
    log.error({ err: err.message }, 'public hot search failed');
    next(err);
  }
});

// GET /search/suggest?keywords=xxx  — 搜索联想词（无需登录）
router.get('/suggest', async (req, res, next) => {
  try {
    const keywords = req.query.keywords || '';
    if (!keywords) {
      return res.json(ok({ order: [], albums: [], artists: [] }));
    }
    const suggest = await netease.fetchSuggest(keywords);
    res.json(ok(suggest));
  } catch (err) {
    log.error({ err: err.message }, 'suggest failed');
    next(err);
  }
});

module.exports = router;

