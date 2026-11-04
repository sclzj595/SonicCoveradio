const NeteaseCloudMusicApi = require('NeteaseCloudMusicApi');
const cookieStore = require('../session/cookieStore');
const { readCookieFromResponse, isValidNeteaseCookie } = require('../util/cookie');
const log = require('../util/logger').of('api:netease');

const {
  search, cloudsearch, search_hot, search_hot_detail, search_suggest,
  song_detail, song_url, song_url_v1,
  login_qr_key, login_qr_create, login_qr_check,
  login_status, logout, user_account,
  user_playlist, playlist_track_all, playlist_detail,
  lyric, lyric_new,
  // ——— 推荐/发现 ———
  personalized, personalized_newsong,
  recommend_resource, recommend_songs,
  top_playlist, top_playlist_highquality, toplist, toplist_detail,
  top_song, top_artists, top_album,
  simi_song, simi_playlist,
  playlist_catlist, playlist_hot,
} = NeteaseCloudMusicApi;

const QUALITY_CANDIDATES = require('../config').qualityCandidates;
const fs = require('fs');
const path = require('path');

const GLOBAL_COOKIE_FILE = path.join(__dirname, '../../.global-cookie');
let globalCookie = '';
try {
  if (fs.existsSync(GLOBAL_COOKIE_FILE)) {
    globalCookie = fs.readFileSync(GLOBAL_COOKIE_FILE, 'utf8').trim();
  }
} catch (e) {
  globalCookie = '';
}

function saveGlobalCookie(c) {
  if (!c || !String(c).trim()) return;
  globalCookie = normalizeCookieHeader(c);
  try {
    fs.writeFileSync(GLOBAL_COOKIE_FILE, globalCookie);
    log.info({ cookieLen: globalCookie.length }, '[Netease] global cookie saved');
  } catch (e) {
    log.warn({ err: e.message }, '[Netease] failed to save global cookie');
  }
}

function normalizeCookieHeader(input) {
  if (!input) return '';
  if (typeof input === 'string') return input.trim();
  if (Array.isArray(input) && input.every(item => typeof item === 'string')) {
    return input.join('; ').trim();
  }
  return '';
}

function hasSvip(loginInfo) {
  return !!(loginInfo && loginInfo.loggedIn && (
    loginInfo.vipLevel === 'svip' ||
    loginInfo.isSvip ||
    Number(loginInfo.vipType || 0) >= 10
  ));
}

function normalizeLoginInfo(profile, account, extra) {
  profile = profile || {};
  account = account || {};
  const userId = profile.userId || profile.user_id || profile.id || account.userId || account.id || '';
  if (!userId && userId !== 0) return { loggedIn: false };
  const vipType = Number(
    account.vipType || profile.vipType ||
    (profile.vipInfo && profile.vipInfo.vipType) ||
    (extra && extra.vipType) || 0
  );
  const isSvip = vipType >= 10;
  const isVip = isSvip || vipType > 0;
  return {
    loggedIn: true,
    userId,
    neteaseUid: userId,
    nickname: profile.nickname || profile.userName || '网易云用户',
    avatar: profile.avatarUrl || profile.avatar || '',
    vipType,
    vipLevel: isSvip ? 'svip' : (isVip ? 'vip' : 'none'),
    isVip,
    isSvip,
  };
}

async function withCookie(platformUserId, fn) {
  const cookie = await cookieStore.load(platformUserId);
  if (!cookie || !isValidNeteaseCookie(cookie)) {
    const err = new Error('NETEASE_COOKIE_MISSING');
    err.code = 'NETEASE_COOKIE_MISSING';
    throw err;
  }
  const result = await fn(cookie);
  await cookieStore.renew(platformUserId).catch(() => {});
  return result;
}

async function createQrKey() {
  const r = await login_qr_key({ timestamp: Date.now() });
  const key = r && r.body && r.body.data && r.body.data.unikey;
  if (!key) throw new Error('NETEASE_QR_KEY_FAILED');
  return key;
}

async function createQrImage(key) {
  const r = await login_qr_create({ key, qrimg: true, timestamp: Date.now() });
  const d = r && r.body && r.body.data;
  return {
    qrUrl: d && d.qrurl || '',
    qrImg: d && d.qrimg || '',
  };
}

async function checkQrStatus(key) {
  let r = await login_qr_check({ key, noCookie: true, timestamp: Date.now() });
  let body = r.body || {};
  let code = Number(body.code || r.code);
  let msg = body.message || r.message || '';
  let cookie = readCookieFromResponse(r);

  if (code === 803 && !cookie) {
    try {
      const retry = await login_qr_check({ key, timestamp: Date.now() });
      const retryCookie = readCookieFromResponse(retry);
      if (retryCookie) {
        r = retry;
        body = retry.body || body;
        code = Number(body.code || retry.code || code);
        msg = body.message || retry.message || msg;
        cookie = retryCookie;
      }
    } catch (retryErr) {
      log.warn({ err: retryErr.message }, 'qr cookie retry failed');
    }
  }

  const profile = body.profile || (body.data && body.data.profile) || {};
  return { code, message: msg, cookie, profile, raw: body };
}

async function getLoginInfo(cookie) {
  if (!cookie) return { loggedIn: false };
  try {
    const st = await login_status({ cookie, timestamp: Date.now() });
    const body = st.body || {};
    const data = body.data || body;
    const info = normalizeLoginInfo(data.profile || body.profile, data.account || body.account, data);
    if (info.loggedIn) return info;
  } catch (e) {
    log.warn({ err: e.message }, 'login_status failed');
  }
  try {
    const acc = await user_account({ cookie, timestamp: Date.now() });
    const body = acc.body || {};
    const info = normalizeLoginInfo(body.profile, body.account, body);
    return info;
  } catch (e) {
    log.warn({ err: e.message }, 'user_account failed');
    return { loggedIn: false };
  }
}

async function logoutNetease(cookie) {
  try { await logout({ cookie, timestamp: Date.now() }); } catch (e) {}
}

function mapArtists(raw) {
  return (raw || [])
    .map((a) => ({ id: a && a.id, name: (a && a.name) || '' }))
    .filter((a) => a.name);
}

function mapSongRecord(s) {
  s = s || {};
  const artists = mapArtists(s.ar || s.artists);
  const album = s.al || s.album || {};
  return {
    provider: 'netease',
    source: 'netease',
    type: 'song',
    id: s.id,
    name: s.name,
    artist: artists.map((a) => a.name).join(' / '),
    artists,
    artistId: artists[0] && artists[0].id,
    album: album.name || '',
    cover: album.picUrl || album.coverUrl || '',
    duration: s.dt || s.duration || 0,
    fee: s.fee,
  };
}

async function searchSongs(keywords, limit, cookie) {
  const result = await cloudsearch({ keywords, limit, cookie, timestamp: Date.now() });
  const songs = result.body && result.body.result && result.body.result.songs || [];
  let mapped = songs.map(mapSongRecord);

  const missing = mapped.filter((s) => !s.cover).map((s) => s.id);
  if (missing.length) {
    try {
      const dd = await song_detail({ ids: missing.join(','), cookie, timestamp: Date.now() });
      const arr = (dd.body && dd.body.songs) || [];
      const idToPic = {};
      arr.forEach((s) => {
        const pic = (s.al && s.al.picUrl) || (s.album && s.album.picUrl) || '';
        if (pic) idToPic[s.id] = pic;
      });
      mapped = mapped.map((s) => s.cover ? s : { ...s, cover: idToPic[s.id] || '' });
    } catch (e) {
      log.warn({ err: e.message }, 'backfill covers failed');
    }
  }
  return mapped;
}

async function fetchHotSearch(cookie) {
  try {
    const r = await withRetry(() =>
      search_hot_detail({ cookie, timestamp: Date.now() }),
      'search_hot_detail'
    );
    const data = r.body && r.body.data;
    if (data && data.list) {
      return data.list.map((item) => ({
        searchWord: item.searchWord,
        hotValue: item.hotValue,
        iconType: item.iconType,
        rank: item.rank,
      }));
    }
  } catch (e) {
    log.warn({ err: e.message }, 'search_hot_detail failed, fallback to search_hot');
  }
  try {
    const r = await withRetry(() =>
      search_hot({ cookie, timestamp: Date.now() }),
      'search_hot'
    );
    const data = r.body && r.body.data;
    if (data && data.hots) {
      return data.hots.map((item) => ({
        searchWord: item.first,
        hotValue: item.second,
        iconType: 0,
        rank: item.position,
      }));
    }
  } catch (e) {
    log.warn({ err: e.message }, 'search_hot failed');
  }
  return [];
}

function withTimeout(promise, ms, label) {
  return Promise.race([
    promise,
    new Promise((_, reject) =>
      setTimeout(() => reject(new Error(`timeout: ${label || 'op'} exceeded ${ms}ms`)), ms)
    ),
  ]);
}

/**
 * 网络瞬断重试包装器（修复 ECONNRESET / 502 等临时错误）
 * 重试策略：指数退避 200ms → 400ms → 800ms，最多 2 次
 */
async function withRetry(fn, label, maxRetries = 2) {
  let lastErr;
  for (let attempt = 0; attempt <= maxRetries; attempt++) {
    try {
      return await fn();
    } catch (err) {
      lastErr = err;
      const msg = (err.message || String(err)).toLowerCase();
      const isTransient = msg.includes('econnreset') || msg.includes('socket hang up')
                       || msg.includes('etimedout') || msg.includes('502');
      if (!isTransient || attempt >= maxRetries) break;
      const delay = Math.min(200 * Math.pow(2, attempt), 2000);
      log.warn({ attempt: attempt + 1, delay, label, err: err.message },
        `withRetry transient error, retrying in ${delay}ms`);
      await new Promise(r => setTimeout(r, delay));
    }
  }
  throw lastErr;
}

async function resolveSongUrl(songId, loginInfo, cookie, qualityPreference) {
  const TIMEOUT_PER_LEVEL = 10000;
  const TOTAL_TIMEOUT_MS = 25000;
  const tTotal = Date.now();

  const svipReady = hasSvip(loginInfo);
  const requested = (qualityPreference || '').toLowerCase();
  let startIdx = QUALITY_CANDIDATES.findIndex((q) => q.level === requested || q.label.toLowerCase() === requested);
  if (startIdx < 0) startIdx = 0;
  const candidates = QUALITY_CANDIDATES.slice(startIdx).filter((q) => !q.svip || svipReady);

  let trialFallback = null;
  let lastData = null;
  let lastError = null;

  for (const q of candidates) {
    if (Date.now() - tTotal > TOTAL_TIMEOUT_MS) {
      log.warn({ songId, elapsedMs: Date.now() - tTotal, remaining: candidates.length },
        'resolveSongUrl total timeout, stopping probe');
      break;
    }

    const t0 = Date.now();
    try {
      let result;
      try {
        result = await withTimeout(
          withRetry(() =>
            song_url_v1({ id: songId, level: q.level, cookie, timestamp: Date.now() }),
            `song_url_v1:${songId}:${q.level}`
          ),
          TIMEOUT_PER_LEVEL, `song_url_v1:${q.level}`
        );
      } catch (e) {
        result = await withTimeout(
          withRetry(() =>
            song_url({ id: songId, br: q.br, cookie, timestamp: Date.now() }),
            `song_url:${songId}:${q.label}`
          ),
          TIMEOUT_PER_LEVEL, `song_url:${q.label}`
        );
      }
      const elapsedMs = Date.now() - t0;
      const d = result.body && result.body.data && result.body.data[0];
      if (d) lastData = d;
      const url = d && d.url;
      const freeTrial = d && d.freeTrialInfo;
      if (url && !freeTrial) {
        log.info({ songId, level: q.level, totalMs: Date.now() - tTotal, elapsedMs }, 'song_url resolved');
        return {
          url, trial: false, playable: true,
          level: q.level, quality: q.label, br: d.br,
          requestedQuality: requested || 'auto',
        };
      }
      if (url && freeTrial && !trialFallback) {
        trialFallback = {
          url, trial: true, playable: true,
          level: q.level, quality: q.label, br: d.br,
          requestedQuality: requested || 'auto',
          trialInfo: freeTrial,
        };
      }
      log.info({ songId, level: q.level, elapsedMs, hasUrl: !!url, isTrial: !!freeTrial }, 'song_url skipping');
    } catch (err) {
      lastError = err;
      log.warn({ err: err.message, level: q.level, elapsedMs: Date.now() - t0 }, 'song_url failed');
    }
  }
  if (trialFallback) return trialFallback;
  return {
    url: null, trial: false, playable: false,
    reason: 'url_unavailable',
    lastCode: lastData && lastData.code,
    fee: lastData && lastData.fee,
    error: lastError && lastError.message,
    requestedQuality: requested || 'auto',
  };
}

async function fetchLyric(songId, cookie) {
  let body = {};
  let source = 'lyric';
  try {
    if (typeof lyric_new === 'function') {
      const nr = await withRetry(() =>
        lyric_new({ id: songId, cookie, timestamp: Date.now() }),
        `lyric_new:${songId}`
      );
      body = nr.body || {};
      source = 'lyric_new';
    }
  } catch (e) {
    log.warn({ err: e.message }, 'lyric_new failed');
  }
  if (!((body.lrc && body.lrc.lyric) || (body.yrc && body.yrc.lyric))) {
    const r = await withRetry(() =>
      lyric({ id: songId, cookie, timestamp: Date.now() }),
      `lyric:${songId}`
    );
    body = r.body || body || {};
    source = 'lyric';
  }
  return {
    lyric: (body.lrc && body.lrc.lyric) || '',
    tlyric: (body.tlyric && body.tlyric.lyric) || '',
    yrc: (body.yrc && body.yrc.lyric) || '',
    source,
  };
}

async function fetchUserPlaylists(neteaseUid, cookie) {
  const all = [];
  let offset = 0;
  const pageSize = 500;
  const maxPages = 10;
  let hasMore = true;

  for (let page = 0; page < maxPages && hasMore; page++) {
    const r = await user_playlist({
      uid: neteaseUid,
      limit: pageSize,
      offset: offset,
      cookie,
      timestamp: Date.now(),
    });
    const chunk = (r.body && r.body.playlist) || [];
    all.push(...chunk);
    hasMore = r.body && r.body.more === true;
    offset += pageSize;
    log.info({ uid: neteaseUid, page, chunk: chunk.length, total: all.length, hasMore },
      'fetchUserPlaylists page');
  }

  const list = all.map((pl) => ({
    id: pl.id,
    name: pl.name,
    cover: pl.coverImgUrl || '',
    trackCount: pl.trackCount || 0,
    playCount: pl.playCount || 0,
    creator: (pl.creator && pl.creator.nickname) || '',
    creatorId: (pl.creator && pl.creator.userId) || 0,
    subscribed: !!pl.subscribed,
    specialType: pl.specialType || 0,
    description: pl.description || '',
  }));
  log.info({ uid: neteaseUid, total: list.length }, 'fetchUserPlaylists done');
  return list;
}

async function fetchPlaylistTracks(playlistId, cookie) {
  // 公开歌单/排行榜场景下用户可能未绑定网易云，使用 globalCookie 兜底
  const effectiveCookie = cookie || globalCookie;
  let playlistMeta = { id: playlistId, name: '', cover: '', trackCount: 0 };
  let rawTracks = [];

  if (typeof playlist_track_all === 'function') {
    try {
      const all = await withRetry(() =>
        playlist_track_all({ id: playlistId, limit: 500, offset: 0, cookie: effectiveCookie, timestamp: Date.now() }),
        `playlist_track_all:${playlistId}`
      );
      rawTracks = (all.body && (all.body.songs || all.body.tracks)) || [];
    } catch (e) {
      log.warn({ err: e.message }, 'playlist_track_all failed, fallback to detail');
    }
  }
  if (!rawTracks.length && typeof playlist_detail === 'function') {
    const detail = await withRetry(() =>
      playlist_detail({ id: playlistId, s: 0, cookie: effectiveCookie, timestamp: Date.now() }),
      `playlist_detail:${playlistId}`
    );
    const pl = (detail.body && detail.body.playlist) || {};
    playlistMeta = { id: pl.id || playlistId, name: pl.name || '', cover: pl.coverImgUrl || '', trackCount: pl.trackCount || 0 };
    rawTracks = pl.tracks || [];
  }
  const tracks = rawTracks.map(mapSongRecord).filter((t) => t.id);
  if (!playlistMeta.trackCount) playlistMeta.trackCount = tracks.length;
  return { playlist: playlistMeta, tracks };
}

async function fetchHotSearch(cookie) {
  try {
    const r = await search_hot_detail({ cookie, timestamp: Date.now() });
    const data = r.body && r.body.data;
    if (data && data.list) {
      return data.list.map((item) => ({
        searchWord: item.searchWord,
        hotValue: item.hotValue,
        iconType: item.iconType,
        rank: item.rank,
      }));
    }
  } catch (e) {
    log.warn({ err: e.message }, 'search_hot_detail failed, fallback to search_hot');
  }
  try {
    const r = await search_hot({ cookie, timestamp: Date.now() });
    const data = r.body && r.body.data;
    if (data && data.hots) {
      return data.hots.map((item) => ({
        searchWord: item.first,
        hotValue: item.second,
        iconType: 0,
        rank: item.position,
      }));
    }
  } catch (e) {
    log.warn({ err: e.message }, 'search_hot failed');
  }
  return [];
}

async function searchSongsPublic(keywords, limit) {
  try {
    const result = await withRetry(() =>
      cloudsearch({ keywords, limit, cookie: globalCookie, timestamp: Date.now() }),
      `search_public:${keywords}`
    );
    const songs = result.body && result.body.result && result.body.result.songs || [];
    let mapped = songs.map(mapSongRecord);

    const missing = mapped.filter((s) => !s.cover).map((s) => s.id);
    if (missing.length) {
      try {
        const dd = await song_detail({ ids: missing.join(','), cookie: globalCookie, timestamp: Date.now() });
        const arr = (dd.body && dd.body.songs) || [];
        const idToPic = {};
        arr.forEach((s) => {
          const pic = (s.al && s.al.picUrl) || (s.album && s.album.picUrl) || '';
          if (pic) idToPic[s.id] = pic;
        });
        mapped = mapped.map((s) => s.cover ? s : { ...s, cover: idToPic[s.id] || '' });
      } catch (e) {
        log.warn({ err: e.message }, 'backfill covers failed');
      }
    }
    return mapped;
  } catch (e) {
    log.warn({ err: e.message }, 'searchSongsPublic failed');
    return [];
  }
}

async function fetchHotSearchPublic() {
  try {
    const r = await withRetry(() =>
      search_hot_detail({ cookie: globalCookie, timestamp: Date.now() }),
      'search_hot_detail_public'
    );
    const data = r.body && r.body.data;
    if (data && data.list) {
      return data.list.map((item) => ({
        searchWord: item.searchWord,
        hotValue: item.hotValue,
        iconType: item.iconType,
        rank: item.rank,
        keyword: item.searchWord,
        count: item.hotValue,
      }));
    }
  } catch (e) {
    log.warn({ err: e.message }, 'search_hot_detail public failed, fallback to search_hot');
  }
  try {
    const r = await withRetry(() =>
      search_hot({ cookie: globalCookie, timestamp: Date.now() }),
      'search_hot_public'
    );
    const data = r.body && r.body.data;
    if (data && data.hots) {
      return data.hots.map((item) => ({
        searchWord: item.first,
        hotValue: item.second,
        iconType: 0,
        rank: item.position,
        keyword: item.first,
        count: item.second,
      }));
    }
  } catch (e) {
    log.warn({ err: e.message }, 'search_hot public failed');
  }
  return [];
}

// ============================================================
// 推荐/发现 API ——— （新增，对标 Mineradio discover/home + 扩展）
// ============================================================

/**
 * 推荐歌单（公共精选，无需登录，globalCookie 兜底）
 */
async function fetchPersonalizedPlaylists(limit = 8) {
  try {
    const r = await personalized({ limit, cookie: globalCookie, timestamp: Date.now() });
    return (r.body && r.body.result) || [];
  } catch (e) {
    log.warn({ err: e.message }, 'fetchPersonalizedPlaylists failed');
    return [];
  }
}

/**
 * 推荐新歌（公共，无需登录）
 */
async function fetchPersonalizedNewsong(limit = 10) {
  try {
    const r = await personalized_newsong({ limit, cookie: globalCookie, timestamp: Date.now() });
    return (r.body && r.body.result) || [];
  } catch (e) {
    log.warn({ err: e.message }, 'fetchPersonalizedNewsong failed');
    return [];
  }
}

/**
 * 每日推荐歌曲（需用户 Cookie）
 */
async function fetchDailySongs(pid) {
  return withCookie(pid, async (cookie) => {
    const r = await recommend_songs({ cookie, timestamp: Date.now() });
    const data = r.body && r.body.data;
    const songs = (data && data.dailySongs) || [];
    return songs.map(mapSongRecord);
  });
}

/**
 * 每日推荐歌单（需用户 Cookie）
 */
async function fetchDailyPlaylists(pid) {
  return withCookie(pid, async (cookie) => {
    const r = await recommend_resource({ cookie, timestamp: Date.now() });
    const data = r.body && r.body.data;
    return (data && data.recommend) || [];
  });
}

/**
 * 热门歌单（按 cat + order，公共，无需登录）
 */
async function fetchTopPlaylists(cat = '全部', order = 'hot', limit = 20, offset = 0) {
  try {
    const r = await top_playlist({ cat, order, limit, offset, cookie: globalCookie, timestamp: Date.now() });
    const pls = (r.body && r.body.playlists) || [];
    return { playlists: pls, total: (r.body && r.body.total) || pls.length };
  } catch (e) {
    log.warn({ err: e.message }, 'fetchTopPlaylists failed');
    return { playlists: [], total: 0 };
  }
}

/**
 * 精品歌单
 */
async function fetchHighqualityPlaylists(cat = '全部', limit = 20, before) {
  try {
    const params = { cat, limit, cookie: globalCookie, timestamp: Date.now() };
    if (before) params.before = before;
    const r = await top_playlist_highquality(params);
    const pls = (r.body && r.body.playlists) || [];
    return { playlists: pls, total: (r.body && r.body.total) || pls.length };
  } catch (e) {
    log.warn({ err: e.message }, 'fetchHighqualityPlaylists failed');
    return { playlists: [], total: 0 };
  }
}

/**
 * 所有榜单
 */
async function fetchToplistList() {
  try {
    const r = await withRetry(() =>
      toplist({ cookie: globalCookie, timestamp: Date.now() }),
      'toplist'
    );
    return (r.body && r.body.list) || [];
  } catch (e) {
    log.warn({ err: e.message }, 'fetchToplistList failed');
    return [];
  }
}

/**
 * 榜单详情（歌曲列表）
 * 注：网易云排行榜本质上是特殊歌单，参考 Mineradio 使用 playlist_track_all +
 * playlist_detail 兜底，避免 toplist_detail 返回字段与单榜不一致导致空列表。
 */
async function fetchToplistDetail(toplistId) {
  try {
    let playlistMeta = { id: toplistId, name: '', cover: '', description: '', trackCount: 0, playCount: 0 };
    let rawTracks = [];

    if (typeof playlist_track_all === 'function') {
      try {
        const all = await withRetry(() =>
          playlist_track_all({ id: toplistId, limit: 500, offset: 0, cookie: globalCookie, timestamp: Date.now() }),
          `playlist_track_all:${toplistId}`
        );
        rawTracks = (all.body && (all.body.songs || all.body.tracks)) || [];
      } catch (e) {
        log.warn({ err: e.message }, 'fetchToplistDetail playlist_track_all failed, fallback to detail');
      }
    }

    if (!rawTracks.length && typeof playlist_detail === 'function') {
      const detail = await withRetry(() =>
        playlist_detail({ id: toplistId, s: 0, cookie: globalCookie, timestamp: Date.now() }),
        `playlist_detail:${toplistId}`
      );
      const pl = (detail.body && detail.body.playlist) || {};
      playlistMeta = {
        id: pl.id || toplistId,
        name: pl.name || '',
        cover: pl.coverImgUrl || '',
        description: pl.description || '',
        trackCount: pl.trackCount || 0,
        playCount: pl.playCount || 0,
      };
      rawTracks = pl.tracks || [];
    }

    const tracks = rawTracks.map(mapSongRecord).filter((t) => t.id);
    return {
      name: playlistMeta.name,
      cover: playlistMeta.cover,
      description: playlistMeta.description,
      trackCount: playlistMeta.trackCount || tracks.length,
      playCount: playlistMeta.playCount || 0,
      tracks,
    };
  } catch (e) {
    log.warn({ err: e.message }, 'fetchToplistDetail failed');
    return { name: '', cover: '', description: '', trackCount: 0, playCount: 0, tracks: [] };
  }
}

/**
 * 新歌速递（type: 0=全部,7=华语,96=欧美,8=日本,16=韩国）
 */
async function fetchNewSongs(areaType = 0, limit = 20) {
  try {
    const r = await top_song({ type: areaType, limit, cookie: globalCookie, timestamp: Date.now() });
    const songs = (r.body && r.body.data) || [];
    return songs.map(mapSongRecord);
  } catch (e) {
    log.warn({ err: e.message }, 'fetchNewSongs failed');
    return [];
  }
}

/**
 * 热门歌手
 */
async function fetchTopArtists(limit = 30, offset = 0) {
  try {
    const r = await top_artists({ limit, offset, cookie: globalCookie, timestamp: Date.now() });
    return (r.body && r.body.artists) || [];
  } catch (e) {
    log.warn({ err: e.message }, 'fetchTopArtists failed');
    return [];
  }
}

/**
 * 新碟上架
 */
async function fetchNewAlbums(area = 'ALL', limit = 20) {
  try {
    const r = await top_album({ area, limit, cookie: globalCookie, timestamp: Date.now() });
    return (r.body && r.body.data) || [];
  } catch (e) {
    log.warn({ err: e.message }, 'fetchNewAlbums failed');
    return [];
  }
}

/**
 * 相似歌曲（公共，无需登录）
 */
async function fetchSimiSongs(songId, limit = 10) {
  try {
    const r = await simi_song({ id: songId, limit, cookie: globalCookie, timestamp: Date.now() });
    const songs = (r.body && r.body.songs) || [];
    return songs.map(mapSongRecord);
  } catch (e) {
    log.warn({ err: e.message, songId }, 'fetchSimiSongs failed');
    return [];
  }
}

/**
 * 相似歌单
 */
async function fetchSimiPlaylists(playlistId, limit = 10) {
  try {
    const r = await simi_playlist({ id: playlistId, limit, cookie: globalCookie, timestamp: Date.now() });
    return (r.body && r.body.playlists) || [];
  } catch (e) {
    log.warn({ err: e.message, playlistId }, 'fetchSimiPlaylists failed');
    return [];
  }
}

/**
 * 歌单分类标签列表
 */
async function fetchPlaylistCategories() {
  try {
    const r = await playlist_catlist({ cookie: globalCookie, timestamp: Date.now() });
    return { categories: (r.body && r.body.categories) || {}, sub: (r.body && r.body.sub) || [] };
  } catch (e) {
    log.warn({ err: e.message }, 'fetchPlaylistCategories failed');
    return { categories: {}, sub: [] };
  }
}

/**
 * 热门歌单标签
 */
async function fetchHotPlaylistTags() {
  try {
    const r = await playlist_hot({ cookie: globalCookie, timestamp: Date.now() });
    return (r.body && r.body.tags) || [];
  } catch (e) {
    log.warn({ err: e.message }, 'fetchHotPlaylistTags failed');
    return [];
  }
}

/**
 * 搜索联想词（使用 search_suggest SDK 模块，无需登录）
 */
async function fetchSuggest(keywords) {
  try {
    const r = await search_suggest({ keywords, cookie: globalCookie, timestamp: Date.now() });
    const result = (r.body && r.body.result) || {};
    return {
      order: (result.order || []).slice(0, 8),
      albums: (result.albums || []).slice(0, 4),
      artists: (result.artists || []).slice(0, 4),
    };
  } catch (e) {
    log.warn({ err: e.message, keywords }, 'fetchSuggest failed');
    return { order: [], albums: [], artists: [] };
  }
}

// ——— 导出 ———
module.exports = {
  withCookie,
  saveGlobalCookie,
  getLoginInfo,
  logoutNetease,
  createQrKey,
  createQrImage,
  checkQrStatus,
  searchSongs,
  searchSongsPublic,
  resolveSongUrl,
  fetchLyric,
  fetchHotSearch,
  fetchHotSearchPublic,
  fetchUserPlaylists,
  fetchPlaylistTracks,
  mapSongRecord,
  normalizeLoginInfo,
  hasSvip,
  // 推荐/发现
  fetchPersonalizedPlaylists,
  fetchPersonalizedNewsong,
  fetchDailySongs,
  fetchDailyPlaylists,
  fetchTopPlaylists,
  fetchHighqualityPlaylists,
  fetchToplistList,
  fetchToplistDetail,
  fetchNewSongs,
  fetchTopArtists,
  fetchNewAlbums,
  fetchSimiSongs,
  fetchSimiPlaylists,
  fetchPlaylistCategories,
  fetchHotPlaylistTags,
  fetchSuggest,
};