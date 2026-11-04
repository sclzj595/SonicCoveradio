// ============================================================
// PlaylistMapper — 网易云歌单 → 统一 Domain 格式
//   对齐 mapSongRecord 的 { provider, source, type, ... } 模式
//   供 Qt / Vue / Mini 三端统一消费，避免各端重复转换
// ============================================================

const log = require('../util/logger').of('mapper:playlist');

/**
 * 将网易云原始歌单对象映射为 Domain Playlist
 * @param {object} pl 网易云原始歌单对象
 * @param {string} tag  附加标签（如 "推荐歌单"、"私人推荐"、"排行榜"）
 * @returns {{ provider: string, source: string, type: string, id: number, name: string, cover: string, trackCount: number, playCount: number, creator: string, creatorId: number, tag: string, description: string, highQuality: boolean }}
 */
function mapPlaylist(pl, tag = '') {
  pl = pl || {};
  const creator = pl.creator || {};
  return {
    provider: 'netease',
    source: 'netease',
    type: 'playlist',
    id: pl.id,
    name: pl.name || pl.title || '',
    cover: pl.coverImgUrl || pl.cover || pl.picUrl || '',
    trackCount: pl.trackCount || pl.trackNumberUpdateTime || 0,
    playCount: pl.playCount || 0,
    creator: creator.nickname || pl.creatorName || '',
    creatorId: creator.userId || pl.userId || 0,
    tag: tag || pl.tag || '',
    description: pl.description || pl.desc || '',
    highQuality: !!(pl.highQuality || pl.highquality || pl.HighQuality),
  };
}

/**
 * 映射歌单列表（去重：同一 id 只保留第一个）
 * @param {Array}  playlists 原始歌单数组
 * @param {string} tag       统一标签
 * @returns {Array}
 */
function mapPlaylistList(playlists, tag = '') {
  if (!Array.isArray(playlists)) return [];
  const seen = new Set();
  const result = [];
  for (const pl of playlists) {
    const mapped = mapPlaylist(pl, tag);
    if (mapped.id && !seen.has(mapped.id)) {
      seen.add(mapped.id);
      result.push(mapped);
    }
  }
  return result;
}

/**
 * 合并多个歌单列表（去重，保持顺序：先出现的优先）
 * @param  {...Array} lists 多个歌单数组
 * @returns {Array}
 */
function mergePlaylistLists(...lists) {
  const seen = new Set();
  const result = [];
  for (const list of lists) {
    if (!Array.isArray(list)) continue;
    for (const pl of list) {
      if (pl.id && !seen.has(pl.id)) {
        seen.add(pl.id);
        result.push(pl);
      }
    }
  }
  return result;
}

module.exports = {
  mapPlaylist,
  mapPlaylistList,
  mergePlaylistLists,
};
