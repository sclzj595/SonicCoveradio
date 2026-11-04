// ============================================================
// RecommendService — 推荐编排层
//   职责：聚合编排（parallelFetch + 去重 + fallback + 排序）
//   不知道 Express/HTTP/路由，只做纯数据编排
// ============================================================

const netease = require('../api/netease');
const { mapPlaylist, mapPlaylistList, mergePlaylistLists } = require('../mapper/PlaylistMapper');
const log = require('../util/logger').of('svc:recommend');

// ============================================================
// 工具：并行执行，部分失败不影响其他
// ============================================================
async function parallelFetch(tasks) {
  const results = await Promise.allSettled(
    tasks.map(({ fn, label }) =>
      fn().then((data) => ({ label, ok: true, data }))
         .catch((err) => ({ label, ok: false, error: err.message }))
    )
  );
  const output = {};
  const errors = [];
  for (const r of results) {
    const v = r.value || {};
    if (v.ok) {
      output[v.label] = v.data;
    } else {
      output[v.label] = null;
      errors.push(v.label);
    }
  }
  return { output, errors };
}

// ============================================================
// 首页发现（对标 Mineradio /api/discover/home，但拆分为 Section[]）
// ============================================================

/**
 * @param {string|number} pid 平台用户 ID（如有绑定网易云则走需登录API）
 * @returns {{ loggedIn: boolean, sections: Array, errors: string[] }}
 */
async function buildHomeFeed(pid) {
  const sections = [];
  const errors = [];
  let loggedIn = false;

  // 检测是否已绑定网易云（cookie 存在即视为已登录）
  try {
    await netease.withCookie(pid, () => Promise.resolve());
    loggedIn = true;
  } catch (e) {
    loggedIn = false;
    log.info({ pid }, 'homeFeed: user not bound, using public APIs');
  }

  // ——— 并行获取所有数据源 ———
  const { output, errors: fetchErrors } = await parallelFetch([
    // 登录用户专属
    ...(loggedIn ? [
      {
        label: 'dailySongs',
        fn: () => netease.fetchDailySongs(pid).catch(() => []),
      },
      {
        label: 'dailyPlaylists',
        fn: () => netease.fetchDailyPlaylists(pid)
          .then((raw) => mapPlaylistList(raw, '私人推荐'))
          .catch(() => []),
      },
    ] : []),
    // 公共数据
    {
      label: 'personalized',
      fn: () => netease.fetchPersonalizedPlaylists(8)
        .then((raw) => mapPlaylistList(raw, '推荐歌单')),
    },
    {
      label: 'newsong',
      fn: () => netease.fetchNewSongs(0, 10),
    },
    {
      label: 'topPlaylists',
      fn: () => netease.fetchTopPlaylists('全部', 'hot', 6).then((r) =>
        mapPlaylistList(r.playlists, '热门歌单')
      ),
    },
    {
      label: 'toplist',
      fn: () => netease.fetchToplistList().catch(() => []),
    },
    {
      label: 'personalizedNewsong',
      fn: () => netease.fetchPersonalizedNewsong(10).catch(() => []),
    },
  ]);
  errors.push(...fetchErrors);

  // ——— 组装 Section[] ———

  // 1. 每日推荐歌曲（仅登录用户）
  if (loggedIn && output.dailySongs && output.dailySongs.length) {
    sections.push({
      type: 'dailySongs',
      title: '每日推荐',
      subtitle: '根据你的口味生成',
      songs: output.dailySongs.slice(0, 30),
    });
  }

  // 2. 推荐歌单（私人推荐 + 公共精选，合并去重）
  const allPlaylists = mergePlaylistLists(
    output.dailyPlaylists || [],
    output.personalized || [],
    output.topPlaylists || [],
  );
  if (allPlaylists.length) {
    sections.push({
      type: 'recommendPlaylists',
      title: '推荐歌单',
      subtitle: loggedIn ? '为你精选' : '热门精选',
      playlists: allPlaylists.slice(0, 12),
    });
  }

  // 3. 排行榜
  if (output.toplist && output.toplist.length) {
    const topItems = output.toplist.slice(0, 6).map((item) => ({
      id: item.id,
      name: item.name,
      cover: item.coverImgUrl || '',
      trackCount: item.trackCount || 0,
      playCount: item.playCount || 0,
      updateFrequency: item.updateFrequency || '',
    }));
    sections.push({
      type: 'rankings',
      title: '排行榜',
      subtitle: '热门榜单',
      rankings: topItems,
    });
  }

  // 4. 新歌速递
  const newSongs = (output.newsong && output.newsong.length)
    ? output.newsong
    : (output.personalizedNewsong || []);
  if (newSongs.length) {
    sections.push({
      type: 'newSongs',
      title: '新歌速递',
      subtitle: '最新上架',
      songs: newSongs.slice(0, 20),
    });
  }

  log.info({ pid, sectionCount: sections.length, loggedIn, errors },
    'buildHomeFeed done');

  return { loggedIn, sections, errors };
}

// ============================================================
// 相似歌曲
// ============================================================
async function buildSimilarSongs(songId, limit = 10) {
  const songs = await netease.fetchSimiSongs(songId, limit);
  return { songs, source: 'netease' };
}

// ============================================================
// 相似歌单
// ============================================================
async function buildSimilarPlaylists(playlistId, limit = 10) {
  const raw = await netease.fetchSimiPlaylists(playlistId, limit);
  return {
    playlists: mapPlaylistList(raw, '相似歌单'),
    source: 'netease',
  };
}

// ============================================================
// 排行榜详情（含歌曲列表）
// ============================================================
async function buildToplistDetail(toplistId) {
  const detail = await netease.fetchToplistDetail(toplistId);
  return detail;
}

// ============================================================
// 歌单分类列表
// ============================================================
async function buildPlaylistCategories() {
  return netease.fetchPlaylistCategories();
}

module.exports = {
  buildHomeFeed,
  buildSimilarSongs,
  buildSimilarPlaylists,
  buildToplistDetail,
  buildPlaylistCategories,
};
