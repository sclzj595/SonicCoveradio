// ============================================================
// Controller: 网易云用户歌单 & 歌单曲目
//   GET /playlist/user         获取已登录用户全部歌单
//   GET /playlist/tracks?id=x  获取某歌单的曲目
// ============================================================

const express = require('express');
const netease = require('../api/netease');
const cookieStore = require('../session/cookieStore');
const { isValidNeteaseCookie } = require('../util/cookie');
const { ok, fail, CODE } = require('../util/response');
const log = require('../util/logger').of('ctrl:playlist');

const router = express.Router();

/**
 * 获取已绑定用户全部歌单
 */
router.get('/user', async (req, res, next) => {
  try {
    const result = await netease.withCookie(req.platformUserId, async (cookie) => {
      const bindInfo = await cookieStore.getBindInfo(req.platformUserId);
      const neteaseUid = bindInfo && bindInfo.neteaseUid;
      if (!neteaseUid) {
        // 退而求其次：从 login_status 获取
        const info = await netease.getLoginInfo(cookie);
        if (!info.loggedIn || !info.neteaseUid) {
          throw new Error('NETEASE_USER_INFO_MISSING');
        }
        return netease.fetchUserPlaylists(info.neteaseUid, cookie);
      }
      return netease.fetchUserPlaylists(neteaseUid, cookie);
    });
    res.json(ok({ playlists: result }));
  } catch (err) {
    if (err.code === 'NETEASE_COOKIE_MISSING') {
      return res.status(401).json(fail(CODE.NETEASE_USER_NOT_BOUND, 'user not bound to netease'));
    }
    log.error({ err: err.message }, 'playlist/user failed');
    next(err);
  }
});

/**
 * 获取某歌单的曲目（支持分页 / 一次 500）
 * 已登录用户优先使用用户 Cookie；未绑定或 Cookie 无效时使用 globalCookie 兜底，
 * 使公开歌单、排行榜等无需登录即可访问。
 */
router.get('/tracks', async (req, res, next) => {
  try {
    const playlistId = req.query.id;
    if (!playlistId) {
      return res.json(fail(CODE.BAD_REQUEST, 'missing playlist id'));
    }

    let userCookie = '';
    try {
      userCookie = await cookieStore.load(req.platformUserId);
    } catch (e) {
      log.warn({ err: e.message, platformUserId: req.platformUserId }, 'load user cookie failed, will fallback to global');
    }

    const cookie = isValidNeteaseCookie(userCookie) ? userCookie : '';
    const result = await netease.fetchPlaylistTracks(playlistId, cookie);
    res.json(ok(result));
  } catch (err) {
    log.error({ err: err.message }, 'playlist/tracks failed');
    next(err);
  }
});

module.exports = router;
