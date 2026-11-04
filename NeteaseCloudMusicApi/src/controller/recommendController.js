// ============================================================
// Controller: 网易云推荐/发现
//   GET /recommend/home       — 首页发现（Section[] 聚合）
//   GET /recommend/daily      — 每日推荐歌曲
//   GET /recommend/similar    — 相似歌曲
//   GET /recommend/simiPlaylist — 相似歌单
//   GET /recommend/toplist    — 排行榜列表
//   GET /recommend/toplist/detail — 排行榜详情（含歌曲）
//   GET /recommend/categories — 歌单分类
// ============================================================

const express = require('express');
const recommendSvc = require('../service/RecommendService');
const netease = require('../api/netease');
const { ok, fail, CODE } = require('../util/response');
const log = require('../util/logger').of('ctrl:recommend');

const router = express.Router();

// ——— 首页发现 ———
router.get('/home', async (req, res, next) => {
  try {
    const pid = req.headers['x-platform-user-id'] || req.query.platformUserId;
    if (!pid) {
      return res.status(400).json(fail(CODE.BAD_REQUEST, 'missing X-Platform-User-Id header'));
    }
    const feed = await recommendSvc.buildHomeFeed(pid);
    res.json(ok(feed));
  } catch (err) {
    log.error({ err: err.message }, 'home feed failed');
    next(err);
  }
});

// ——— 每日推荐歌曲 ———
router.get('/daily', async (req, res, next) => {
  try {
    const pid = req.headers['x-platform-user-id'] || req.query.platformUserId;
    if (!pid) {
      return res.status(400).json(fail(CODE.BAD_REQUEST, 'missing X-Platform-User-Id header'));
    }
    const songs = await netease.fetchDailySongs(pid);
    res.json(ok({ songs, total: songs.length }));
  } catch (err) {
    if (err.code === 'NETEASE_COOKIE_MISSING') {
      return res.status(401).json(fail(CODE.NETEASE_USER_NOT_BOUND, 'user not bound to netease'));
    }
    log.error({ err: err.message }, 'daily songs failed');
    next(err);
  }
});

// ——— 相似歌曲 ———
router.get('/similar', async (req, res, next) => {
  try {
    const songId = req.query.songId || req.query.id;
    const limit = Math.max(1, Math.min(50, parseInt(req.query.limit || '10', 10)));
    if (!songId) {
      return res.json(fail(CODE.BAD_REQUEST, 'missing songId'));
    }
    const result = await recommendSvc.buildSimilarSongs(songId, limit);
    res.json(ok(result));
  } catch (err) {
    log.error({ err: err.message }, 'similar songs failed');
    next(err);
  }
});

// ——— 相似歌单 ———
router.get('/simiPlaylist', async (req, res, next) => {
  try {
    const playlistId = req.query.playlistId || req.query.id;
    const limit = Math.max(1, Math.min(50, parseInt(req.query.limit || '10', 10)));
    if (!playlistId) {
      return res.json(fail(CODE.BAD_REQUEST, 'missing playlistId'));
    }
    const result = await recommendSvc.buildSimilarPlaylists(playlistId, limit);
    res.json(ok(result));
  } catch (err) {
    log.error({ err: err.message }, 'similar playlists failed');
    next(err);
  }
});

// ——— 排行榜列表 ———
router.get('/toplist', async (req, res, next) => {
  try {
    const list = await netease.fetchToplistList();
    res.json(ok({ list, total: list.length }));
  } catch (err) {
    log.error({ err: err.message }, 'toplist failed');
    next(err);
  }
});

// ——— 排行榜详情（含歌曲） ———
router.get('/toplist/detail', async (req, res, next) => {
  try {
    const toplistId = req.query.id || req.query.toplistId;
    if (!toplistId) {
      return res.json(fail(CODE.BAD_REQUEST, 'missing id'));
    }
    const detail = await recommendSvc.buildToplistDetail(toplistId);
    res.json(ok(detail));
  } catch (err) {
    log.error({ err: err.message }, 'toplist detail failed');
    next(err);
  }
});

// ——— 歌单分类 ———
router.get('/categories', async (req, res, next) => {
  try {
    const cats = await recommendSvc.buildPlaylistCategories();
    res.json(ok(cats));
  } catch (err) {
    log.error({ err: err.message }, 'playlist categories failed');
    next(err);
  }
});

module.exports = router;
