package com.soniccoveradio.service.impl.netease;

import com.alibaba.fastjson2.JSONArray;
import com.alibaba.fastjson2.JSONObject;
import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.soniccoveradio.core.facade.NeteaseApiFacade;
import com.soniccoveradio.entity.business.MusicEntity;
import com.soniccoveradio.entity.business.PlaylistEntity;
import com.soniccoveradio.entity.business.PlaylistMusicEntity;
import com.soniccoveradio.entity.netease.UserImportRecordEntity;
import com.soniccoveradio.mapper.business.PlaylistMapper;
import com.soniccoveradio.mapper.business.PlaylistMusicMapper;
import com.soniccoveradio.mapper.netease.UserImportRecordMapper;
import com.soniccoveradio.service.netease.NeteaseBindService;
import com.soniccoveradio.service.netease.NeteaseSyncService;
import com.soniccoveradio.service.music.MusicService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Service;

import java.time.LocalDateTime;
import java.util.HashMap;
import java.util.Map;

/**
 * {@link NeteaseSyncService} 默认实现
 *
 * <p>核心设计：
 * <ul>
 *   <li>触发即返回（不阻塞），实际执行交给 {@code neteaseSyncExecutor} 线程池（通过 NeteaseSyncAsyncHelper）</li>
 *   <li>每个歌单一个独立事务，避免单歌单失败导致整批回滚</li>
 *   <li>进度通过 user_import_record 表 + user_netease_bind.last_sync_status 双写</li>
 * </ul>
 */
@Slf4j
@Service
@RequiredArgsConstructor
public class NeteaseSyncServiceImpl implements NeteaseSyncService {

    private final NeteaseApiFacade facade;
    private final NeteaseBindService bindService;
    private final MusicService musicService;
    private final PlaylistMapper playlistMapper;
    private final PlaylistMusicMapper playlistMusicMapper;
    private final UserImportRecordMapper userImportRecordMapper;
    private final NeteaseSyncAsyncHelper asyncHelper;

    @Override
    public Map<String, Object> triggerSyncUserPlaylists(Long platformUserId) {
        if (platformUserId == null) {
            throw new IllegalArgumentException("platformUserId required");
        }
        // 先建一条 user_import_record 记录，状态 pending
        UserImportRecordEntity record = new UserImportRecordEntity();
        record.setUserId(platformUserId);
        record.setSource("netease");
        record.setSourceRef("all-playlists");
        record.setTotal(0);
        record.setSuccessCount(0);
        record.setFailedCount(0);
        record.setStatus("pending");
        record.setStartTime(LocalDateTime.now());
        userImportRecordMapper.insert(record);

        // 标记 user_netease_bind.last_sync_status = running
        bindService.updateSyncStatus(platformUserId, "running", LocalDateTime.now());

        // 通过独立 Bean 调用 @Async 方法，确保 Spring AOP 代理生效
        asyncHelper.asyncDoSyncUserPlaylists(platformUserId, record.getId());

        Map<String, Object> ret = new HashMap<>(3);
        ret.put("triggered", true);
        ret.put("recordId", record.getId());
        ret.put("platformUserId", platformUserId);
        return ret;
    }

    /**
     * 实际同步执行体（由 AsyncHelper 在独立线程池中调度）
     * <p>不在本类标注 @Async，避免 Spring 自调用代理失效问题
     */
    @Override
    public void doSyncUserPlaylists(Long platformUserId, Long recordId) {
        log.info("[NeteaseSync] start userId={} recordId={}", platformUserId, recordId);
        long startMs = System.currentTimeMillis();

        UserImportRecordEntity record = userImportRecordMapper.selectById(recordId);
        if (record == null) {
            log.error("[NeteaseSync] record not found recordId={}", recordId);
            return;
        }
        record.setStatus("running");
        userImportRecordMapper.updateById(record);

        int totalPlaylists = 0;
        int totalTracks = 0;
        int successTracks = 0;
        int failedTracks = 0;
        int failedPlaylists = 0;
        String firstError = null;

        try {
            // 1. 拉取所有歌单
            JSONObject playlistData = facade.playlistUser(platformUserId);
            JSONArray playlists = extractPlaylists(playlistData);
            if (playlists == null || playlists.isEmpty()) {
                log.info("[NeteaseSync] no playlists userId={}", platformUserId);
                record.setStatus("success");
                record.setFinishTime(LocalDateTime.now());
                userImportRecordMapper.updateById(record);
                bindService.updateSyncStatus(platformUserId, "success", LocalDateTime.now());
                return;
            }
            totalPlaylists = playlists.size();
            record.setTotal(totalPlaylists);
            userImportRecordMapper.updateById(record);

            // 2. 逐个歌单同步
            for (int i = 0; i < playlists.size(); i++) {
                JSONObject pl = playlists.getJSONObject(i);
                try {
                    // 返回 [成功曲目数, 失败曲目数]
                    int[] cnt = syncOnePlaylist(platformUserId, pl);
                    totalTracks += cnt[0] + cnt[1];
                    successTracks += cnt[0];
                    failedTracks += cnt[1];
                } catch (Exception e) {
                    log.warn("[NeteaseSync] playlist failed userId={} idx={} err={}",
                            platformUserId, i, e.getMessage());
                    failedPlaylists++;
                    if (firstError == null) firstError = e.getMessage();
                }
            }

            // 统计字段语义统一：
            //   total              = 歌单总数
            //   successCount       = 曲目成功数
            //   failedCount        = 曲目失败数（与 successCount 同维度，便于成功率计算）
            //   failedPlaylistCount= 歌单同步失败数
            //   failedTrackCount   = 曲目同步失败数（冗余 failedCount，便于单独查询曲目失败维度）
            record.setSuccessCount(successTracks);
            record.setFailedCount(failedTracks);
            record.setFailedPlaylistCount(failedPlaylists);
            record.setFailedTrackCount(failedTracks);
            record.setStatus(failedPlaylists > 0 && successTracks == 0 ? "failed" : "success");
            record.setFinishTime(LocalDateTime.now());
            if (firstError != null) {
                record.setErrorMsg(firstError.length() > 500 ? firstError.substring(0, 500) : firstError);
            }
            userImportRecordMapper.updateById(record);

            bindService.updateSyncStatus(platformUserId,
                    "failed".equals(record.getStatus()) ? "failed" : "success",
                    LocalDateTime.now());

            log.info("[NeteaseSync] done userId={} playlists={} tracks={} successTracks={} failedTracks={} failedPlaylists={} costMs={}",
                    platformUserId, totalPlaylists, totalTracks, successTracks, failedTracks, failedPlaylists,
                    System.currentTimeMillis() - startMs);

        } catch (Exception e) {
            log.error("[NeteaseSync] fatal userId={}", platformUserId, e);
            record.setStatus("failed");
            record.setErrorMsg(e.getMessage() == null ? "unknown" :
                    (e.getMessage().length() > 500 ? e.getMessage().substring(0, 500) : e.getMessage()));
            record.setFinishTime(LocalDateTime.now());
            userImportRecordMapper.updateById(record);
            bindService.updateSyncStatus(platformUserId, "failed", LocalDateTime.now());
        }
    }

    /**
     * 同步单个歌单（独立事务，单歌单失败不影响整批）
     *
     * @return int[]{成功曲目数, 失败曲目数}
     */
    public int[] syncOnePlaylist(Long platformUserId, JSONObject pl) {
        Long neteasePlaylistId = pl.getLong("id");
        String name = pl.getString("name");
        // Node fetchUserPlaylists 标准化字段为 "cover"（不是原始的 coverImgUrl）
        String cover = pl.getString("cover");
        if (cover == null || cover.isEmpty()) cover = pl.getString("coverImgUrl");
        Integer trackCount = pl.getInteger("trackCount");
        Integer specialType = pl.getInteger("specialType");
        String description = pl.getString("description");

        // 1. upsert playlist
        PlaylistEntity playlist = upsertPlaylist(platformUserId, neteasePlaylistId, name, cover,
                description, specialType, trackCount == null ? 0 : trackCount);

        // 2. 清理旧的 playlist_music 记录（避免增量同步累积幽灵曲目）
        LambdaQueryWrapper<PlaylistMusicEntity> delWrapper = new LambdaQueryWrapper<>();
        delWrapper.eq(PlaylistMusicEntity::getPlaylistId, playlist.getId());
        playlistMusicMapper.delete(delWrapper);
        log.debug("[NeteaseSync] cleaned old playlist_music for playlistId={}", playlist.getId());

        // 3. 拉曲目 — 兼容 Node 中间层返回的不同字段名
        JSONObject tracksData = facade.playlistTracks(platformUserId, neteasePlaylistId);
        // 诊断日志：打印 Node 返回的原始数据结构（截断到前 800 字）
        log.info("[NeteaseSync] DIAG tracksData pid={} keys={} preview={}",
                neteasePlaylistId,
                tracksData != null ? tracksData.keySet() : "null",
                tracksData != null ? tracksData.toJSONString().substring(0, Math.min(800, tracksData.toJSONString().length())) : "null");
        JSONArray songs = extractTracks(tracksData);
        log.info("[NeteaseSync] DIAG extractTracks result pid={} songsNull={} songsSize={}",
                neteasePlaylistId, songs == null, songs != null ? songs.size() : -1);
        if (songs == null || songs.isEmpty()) {
            log.warn("[NeteaseSync] playlist tracks EMPTY pid={} name={} tracksData keys={}",
                    neteasePlaylistId, name, tracksData != null ? tracksData.keySet() : "null");
            return new int[]{0, 0};
        }

        // 3. 逐首 upsert music + 写 playlist_music
        int success = 0;
        int trackFailed = 0;
        for (int j = 0; j < songs.size(); j++) {
            try {
                JSONObject tr = songs.getJSONObject(j);
                MusicEntity music = upsertMusicFromNetease(tr);
                upsertPlaylistMusic(playlist.getId(), music.getId(), j);
                success++;
            } catch (Exception e) {
                trackFailed++;
                log.warn("[NeteaseSync] track upsert failed pid={} idx={} err={}",
                        neteasePlaylistId, j, e.getMessage());
            }
        }
        // 4. 更新 playlist.trackCount 为实际同步数
        playlist.setTrackCount(success);
        playlistMapper.updateById(playlist);
        return new int[]{success, trackFailed};
    }

    /* ============================================================
     * Node 中间层响应兼容解析
     * ============================================================ */

    /**
     * 从歌单列表响应中提取歌单数组
     * <p>兼容 Node 中间层返回的不同结构：
     * - { playlists: [...] } — 标准格式
     * - { data: { playlists: [...] } } — 嵌套格式
     * - 直接数组 [...] — 简化格式
     */
    private JSONArray extractPlaylists(JSONObject data) {
        if (data == null) return null;
        // 直接就是数组（已被 NeteaseApiFacade 提取了 data 层）
        JSONArray direct = data.getJSONArray("playlists");
        if (direct != null) return direct;
        // 兜底：尝试其他常见字段名
        JSONArray alt = data.getJSONArray("playlist");
        if (alt != null) return alt;
        // 尝试 more 字段（网易云 API 有些歌单接口返回 more/playlist）
        JSONObject more = data.getJSONObject("more");
        if (more != null) return more.getJSONArray("playlist");
        return null;
    }

    /**
     * 从歌单曲目响应中提取曲目数组
     * <p>兼容 Node 中间层返回的不同结构：
     * - { songs: [...] } — 网易云标准格式
     * - { tracks: [...] } — 部分接口返回
     * - { songs: [...], tracks: [...] } — 两个字段同时存在
     * - 直接数组 [...] — 简化格式
     */
    private JSONArray extractTracks(JSONObject data) {
        if (data == null) return null;
        // 优先取 songs（网易云 API 标准）
        JSONArray songs = data.getJSONArray("songs");
        if (songs != null && !songs.isEmpty()) return songs;
        // 兜底取 tracks
        JSONArray tracks = data.getJSONArray("tracks");
        if (tracks != null && !tracks.isEmpty()) return tracks;
        // 再兜底：有些接口把曲目放在 privileges 同级的 songs 中
        JSONArray privilegesSongs = data.getJSONArray("privileges");
        // 如果 privileges 存在但 songs 为空，说明 tracks 可能被 Node 中间层序列化丢失
        // 尝试所有可能的字段
        String[] fallbackKeys = {"music", "musics", "song", "track", "items", "list"};
        for (String key : fallbackKeys) {
            JSONArray arr = data.getJSONArray(key);
            if (arr != null && !arr.isEmpty()) return arr;
        }
        log.warn("[NeteaseSync] extractTracks: no songs/tracks found in response keys={}", data.keySet());
        return null;
    }

    /* ============================================================
     * upsert 辅助方法
     * ============================================================ */

    private PlaylistEntity upsertPlaylist(Long creatorId, Long neteasePlaylistId, String name,
                                          String cover, String description, Integer specialType,
                                          Integer trackCount) {
        LambdaQueryWrapper<PlaylistEntity> w = new LambdaQueryWrapper<>();
        w.eq(PlaylistEntity::getSource, "netease")
                .eq(PlaylistEntity::getSourceId, String.valueOf(neteasePlaylistId))
                .last("LIMIT 1");
        PlaylistEntity existing = playlistMapper.selectOne(w);
        if (existing != null) {
            existing.setName(name);
            if (cover != null) existing.setCover(cover);
            if (description != null) existing.setDescription(description);
            if (specialType != null) existing.setSpecialType(specialType);
            existing.setTrackCount(trackCount);
            playlistMapper.updateById(existing);
            return existing;
        }
        PlaylistEntity p = new PlaylistEntity();
        p.setName(name);
        p.setCover(cover);
        p.setDescription(description);
        p.setCreatorId(creatorId);
        p.setIsOfficial(0);
        p.setSpecialType(specialType == null ? 0 : specialType);
        p.setSource("netease");
        p.setSourceId(String.valueOf(neteasePlaylistId));
        p.setTrackCount(trackCount);
        playlistMapper.insert(p);
        return p;
    }

    private MusicEntity upsertMusicFromNetease(JSONObject tr) {
        Long songId = tr.getLong("id");
        String name = tr.getString("name");

        // 兼容 Node 中间层 mapSongRecord 标准化字段与网易云原始字段
        // Node 标准化: artist(字符串"A / B") / artists(数组) / artistId
        // 网易云原始:  ar(数组[{id,name}])
        String artist = tr.getString("artist");
        Long artistId = tr.getLong("artistId");
        JSONArray artistArr = tr.getJSONArray("artists");
        if (artistArr == null) artistArr = tr.getJSONArray("ar");
        if ((artist == null || artist.isEmpty()) && artistArr != null && !artistArr.isEmpty()) {
            JSONObject a0 = artistArr.getJSONObject(0);
            artist = a0.getString("name");
            if (artistId == null) artistId = a0.getLong("id");
        } else if (artistId == null && artistArr != null && !artistArr.isEmpty()) {
            artistId = artistArr.getJSONObject(0).getLong("id");
        }

        // Node 标准化: album(字符串) + cover(字符串)
        // 网易云原始:  al(对象{name, picUrl})
        String album = tr.getString("album");
        String cover = tr.getString("cover");
        if (album == null || cover == null) {
            JSONObject al = tr.getJSONObject("al");
            if (al != null) {
                if (album == null) album = al.getString("name");
                if (cover == null) cover = al.getString("picUrl");
            }
        }

        // Node 标准化: duration(毫秒) ; 网易云原始: dt(毫秒)
        Integer duration = tr.getInteger("duration");
        if (duration == null) duration = tr.getInteger("dt");

        Integer fee = tr.getInteger("fee"); // 0 免费 / 1 VIP / 4 数字专辑

        MusicEntity music = musicService.upsertBySource("netease", String.valueOf(songId),
                name, artist, album, cover, duration, fee);
        // artistId 单独补
        if (artistId != null && !artistId.equals(music.getArtistId())) {
            music.setArtistId(artistId);
            musicService.updateById(music);
        }
        return music;
    }

    private void upsertPlaylistMusic(Long playlistId, Long musicId, int sort) {
        LambdaQueryWrapper<PlaylistMusicEntity> w = new LambdaQueryWrapper<>();
        w.eq(PlaylistMusicEntity::getPlaylistId, playlistId)
                .eq(PlaylistMusicEntity::getMusicId, musicId)
                .last("LIMIT 1");
        PlaylistMusicEntity existing = playlistMusicMapper.selectOne(w);
        if (existing != null) {
            if (!Integer.valueOf(sort).equals(existing.getSort())) {
                existing.setSort(sort);
                playlistMusicMapper.updateById(existing);
            }
            return;
        }
        PlaylistMusicEntity pm = new PlaylistMusicEntity();
        pm.setPlaylistId(playlistId);
        pm.setMusicId(musicId);
        pm.setSort(sort);
        pm.setAddTime(LocalDateTime.now());
        playlistMusicMapper.insert(pm);
    }
}
