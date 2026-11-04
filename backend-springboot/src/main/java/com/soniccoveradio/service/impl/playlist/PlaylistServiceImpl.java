package com.soniccoveradio.service.impl.playlist;

import com.alibaba.fastjson2.JSONArray;
import com.alibaba.fastjson2.JSONObject;
import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.soniccoveradio.core.common.exception.BizException;
import com.soniccoveradio.core.facade.NeteaseApiFacade;
import com.soniccoveradio.dto.playlist.CreatePlaylistDTO;
import com.soniccoveradio.dto.vo.PlaylistDetailVO;
import com.soniccoveradio.dto.vo.PlaylistVO;
import com.soniccoveradio.dto.vo.SearchResultVO;
import com.soniccoveradio.entity.business.PlaylistEntity;
import com.soniccoveradio.entity.business.PlaylistMusicEntity;
import com.soniccoveradio.entity.business.MusicEntity;
import com.soniccoveradio.mapper.business.PlaylistMapper;
import com.soniccoveradio.mapper.business.PlaylistMusicMapper;
import com.soniccoveradio.mapper.business.MusicMapper;
import com.soniccoveradio.service.playlist.PlaylistService;
import com.soniccoveradio.service.music.MusicService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.stream.Collectors;

@Slf4j
@Service
@RequiredArgsConstructor
public class PlaylistServiceImpl implements PlaylistService {

    private final PlaylistMapper playlistMapper;
    private final PlaylistMusicMapper playlistMusicMapper;
    private final MusicMapper musicMapper;
    private final NeteaseApiFacade neteaseApiFacade;
    private final MusicService musicService;

    @Override
    @Transactional
    public PlaylistVO create(Long userId, CreatePlaylistDTO dto) {
        PlaylistEntity e = new PlaylistEntity();
        e.setName(dto.getName());
        e.setCover(dto.getCover());
        e.setDescription(dto.getDescription());
        e.setCreatorId(userId);
        e.setIsOfficial(0);
        e.setSource("local");
        e.setTrackCount(0);
        playlistMapper.insert(e);
        return toVO(e);
    }

    @Override
    @Transactional
    public PlaylistVO update(Long playlistId, Long userId, String name, String cover, String description) {
        PlaylistEntity e = requireOwn(playlistId, userId);
        if (name != null) e.setName(name);
        if (cover != null) e.setCover(cover);
        if (description != null) e.setDescription(description);
        playlistMapper.updateById(e);
        return toVO(e);
    }

    @Override
    @Transactional
    public void delete(Long playlistId, Long userId) {
        requireOwn(playlistId, userId);
        LambdaQueryWrapper<PlaylistMusicEntity> w = new LambdaQueryWrapper<>();
        w.eq(PlaylistMusicEntity::getPlaylistId, playlistId);
        playlistMusicMapper.delete(w);
        playlistMapper.deleteById(playlistId);
    }

    @Override
    public PlaylistDetailVO detail(Long playlistId) {
        PlaylistEntity e = playlistMapper.selectById(playlistId);
        if (e == null) {
            // 本地不存在：尝试作为网易云 sourceId 实时拉取并持久化（首页排行榜/推荐歌单场景）
            e = loadNeteasePlaylistBySourceId(playlistId);
            if (e == null) throw BizException.of(3001, "歌单不存在");
        }
        PlaylistDetailVO vo = toDetailVO(e);
        LambdaQueryWrapper<PlaylistMusicEntity> w = new LambdaQueryWrapper<>();
        w.eq(PlaylistMusicEntity::getPlaylistId, e.getId()).orderByAsc(PlaylistMusicEntity::getSort);
        List<PlaylistMusicEntity> pms = playlistMusicMapper.selectList(w);
        if (!pms.isEmpty()) {
            Set<Long> ids = pms.stream().map(PlaylistMusicEntity::getMusicId).collect(Collectors.toSet());
            List<MusicEntity> musics = musicMapper.selectBatchIds(ids);
            Map<Long, MusicEntity> map = musics.stream().collect(Collectors.toMap(MusicEntity::getId, m -> m));
            List<SearchResultVO> tracks = new ArrayList<>();
            for (PlaylistMusicEntity pm : pms) {
                MusicEntity m = map.get(pm.getMusicId());
                if (m != null) tracks.add(musicToVO(m));
            }
            vo.setTracks(tracks);
        } else if ("netease".equals(e.getSource()) && e.getSourceId() != null) {
            // Netease playlist with empty DB → fallback to real-time Node API
            // (aligns with Mineradio behavior: fetch tracks directly, no DB dependency)
            vo.setTracks(loadTracksFromNeteaseFallback(e));
        }
        return vo;
    }

    /**
     * 当本地数据库找不到歌单时，尝试把 playlistId 作为网易云 sourceId 实时拉取并持久化。
     * 用于首页排行榜/推荐歌单点击后直接播放。
     */
    private PlaylistEntity loadNeteasePlaylistBySourceId(Long sourceId) {
        try {
            // 用 0L 让 Node 层使用 globalCookie 访问公开歌单/排行榜
            JSONObject data = neteaseApiFacade.playlistTracks(0L, sourceId);
            if (data == null) {
                log.warn("[PlaylistDetail] netease fallback returned null, sourceId={}", sourceId);
                return null;
            }
            JSONArray tracksArr = data.getJSONArray("tracks");
            if (tracksArr == null || tracksArr.isEmpty()) {
                log.warn("[PlaylistDetail] netease fallback returned empty tracks, sourceId={}", sourceId);
                return null;
            }

            String name = data.getString("name");
            String cover = data.getString("cover");
            if (name == null || name.isEmpty()) name = "网易云歌单 " + sourceId;

            PlaylistEntity e = new PlaylistEntity();
            e.setName(name);
            e.setCover(cover);
            e.setDescription("");
            e.setCreatorId(0L);
            e.setIsOfficial(1);
            e.setSource("netease");
            e.setSourceId(String.valueOf(sourceId));
            e.setTrackCount(tracksArr.size());
            playlistMapper.insert(e);

            int sort = 1;
            for (int i = 0; i < tracksArr.size(); i++) {
                JSONObject tr = tracksArr.getJSONObject(i);
                if (tr == null || tr.getLong("id") == null) continue;
                String neteaseId = String.valueOf(tr.getLong("id"));

                MusicEntity music = musicService.upsertBySource("netease", neteaseId,
                        tr.getString("name"), tr.getString("artist"),
                        tr.getString("album"), tr.getString("cover"),
                        tr.getInteger("duration"), tr.getInteger("fee"));

                PlaylistMusicEntity pm = new PlaylistMusicEntity();
                pm.setPlaylistId(e.getId());
                pm.setMusicId(music.getId());
                pm.setSort(sort++);
                playlistMusicMapper.insert(pm);
            }

            log.info("[PlaylistDetail] loaded netease playlist as sourceId={}, localId={}, tracks={}",
                    sourceId, e.getId(), tracksArr.size());
            return e;
        } catch (Exception ex) {
            log.warn("[PlaylistDetail] loadNeteasePlaylistBySourceId failed sourceId={} err={}",
                    sourceId, ex.getMessage());
            return null;
        }
    }

    /**
     * Real-time fallback: call Node API directly to fetch playlist tracks.
     * Used when playlist_music is empty for a Netease-sourced playlist
     * (e.g., sync hasn't completed yet or failed).
     * <p>Returns an empty list on any error (cookie expired, API failure, etc.)
     * so the frontend gracefully shows "no tracks" rather than crashing.
     */
    private List<SearchResultVO> loadTracksFromNeteaseFallback(PlaylistEntity playlist) {
        try {
            Long neteasePlaylistId = Long.parseLong(playlist.getSourceId());
            Long platformUserId = playlist.getCreatorId();
            log.info("[PlaylistDetail] fallback: fetching tracks from Node API playlistId={} neteasePid={} userId={}",
                    playlist.getId(), neteasePlaylistId, platformUserId);
            long start = System.currentTimeMillis();

            JSONObject tracksData = neteaseApiFacade.playlistTracks(platformUserId, neteasePlaylistId);
            JSONArray tracksArr = tracksData != null ? tracksData.getJSONArray("tracks") : null;
            if (tracksArr == null || tracksArr.isEmpty()) {
                log.warn("[PlaylistDetail] fallback: Node returned empty tracks pid={}", neteasePlaylistId);
                return Collections.emptyList();
            }

            List<SearchResultVO> result = new ArrayList<>(tracksArr.size());
            for (int i = 0; i < tracksArr.size(); i++) {
                JSONObject tr = tracksArr.getJSONObject(i);
                if (tr == null || tr.getLong("id") == null) continue;
                String neteaseId = String.valueOf(tr.getLong("id"));
                String name = tr.getString("name");
                String artist = tr.getString("artist");
                String album = tr.getString("album");
                String cover = tr.getString("cover");
                Integer duration = tr.getInteger("duration");
                Integer fee = tr.getInteger("fee");

                // Upsert 到 DB（与 syncOnePlaylist 一致），获得 MySQL 自增 ID
                // 这样 getLyric() / getPlayUrl() 才能通过 DB id 查找到记录
                MusicEntity music = musicService.upsertBySource("netease", neteaseId,
                        name, artist, album, cover, duration, fee);

                SearchResultVO vo = new SearchResultVO();
                vo.setMusicId(music.getId());           // ← MySQL 自增 ID（关键！）
                vo.setName(name);
                vo.setArtist(artist);
                vo.setArtistId(tr.getLong("artistId"));
                vo.setAlbum(album);
                vo.setCover(cover);
                vo.setDuration(duration);
                vo.setSource("netease");
                vo.setSourceId(neteaseId);
                vo.setFee(fee);
                result.add(vo);
            }

            log.info("[PlaylistDetail] fallback done: pid={} tracks={} costMs={}",
                    neteasePlaylistId, result.size(), System.currentTimeMillis() - start);
            return result;
        } catch (Exception ex) {
            log.warn("[PlaylistDetail] fallback failed playlistId={} err={}",
                    playlist.getId(), ex.getMessage());
            return Collections.emptyList();
        }
    }

    @Override
    public List<PlaylistVO> list(Long userId) {
        LambdaQueryWrapper<PlaylistEntity> w = new LambdaQueryWrapper<>();
        w.eq(PlaylistEntity::getCreatorId, userId).orderByDesc(PlaylistEntity::getCreateTime);
        return playlistMapper.selectList(w).stream().map(this::toVO).collect(Collectors.toList());
    }

    @Override
    @Transactional
    public void addTrack(Long playlistId, Long userId, Long musicId) {
        requireOwn(playlistId, userId);
        if (musicMapper.selectById(musicId) == null) throw BizException.of(3002, "歌曲不存在");
        LambdaQueryWrapper<PlaylistMusicEntity> w = new LambdaQueryWrapper<>();
        w.eq(PlaylistMusicEntity::getPlaylistId, playlistId)
                .eq(PlaylistMusicEntity::getMusicId, musicId);
        if (playlistMusicMapper.selectOne(w) != null) throw BizException.of(3003, "已存在");
        PlaylistMusicEntity pm = new PlaylistMusicEntity();
        pm.setPlaylistId(playlistId);
        pm.setMusicId(musicId);
        Integer maxSort = playlistMusicMapper.selectList(
                new LambdaQueryWrapper<PlaylistMusicEntity>().eq(PlaylistMusicEntity::getPlaylistId, playlistId)
                        .orderByDesc(PlaylistMusicEntity::getSort).last("LIMIT 1"))
                .stream().findFirst().map(PlaylistMusicEntity::getSort).orElse(0);
        pm.setSort(maxSort + 1);
        playlistMusicMapper.insert(pm);
        refreshTrackCount(playlistId);
    }

    @Override
    @Transactional
    public void removeTrack(Long playlistId, Long userId, Long musicId) {
        requireOwn(playlistId, userId);
        LambdaQueryWrapper<PlaylistMusicEntity> w = new LambdaQueryWrapper<>();
        w.eq(PlaylistMusicEntity::getPlaylistId, playlistId)
                .eq(PlaylistMusicEntity::getMusicId, musicId);
        playlistMusicMapper.delete(w);
        refreshTrackCount(playlistId);
    }

    @Override
    @Transactional
    public void reorderTracks(Long playlistId, Long userId, List<Long> trackIds) {
        requireOwn(playlistId, userId);

        // 1. 加载该歌单的所有关联记录（按 sort 升序，与 detail 一致）
        LambdaQueryWrapper<PlaylistMusicEntity> w = new LambdaQueryWrapper<>();
        w.eq(PlaylistMusicEntity::getPlaylistId, playlistId)
                .orderByAsc(PlaylistMusicEntity::getSort);
        List<PlaylistMusicEntity> pms = playlistMusicMapper.selectList(w);

        // 2. 构建 musicId → entity 的映射
        Map<Long, PlaylistMusicEntity> entityMap = pms.stream()
                .collect(Collectors.toMap(PlaylistMusicEntity::getMusicId, e -> e));

        if (entityMap.size() != trackIds.size()) {
            throw BizException.of(3005, "曲目数量不匹配");
        }

        // 3. 按传入顺序批量更新 sort 值
        int sort = 1;
        for (Long musicId : trackIds) {
            PlaylistMusicEntity entity = entityMap.get(musicId);
            if (entity == null) {
                throw BizException.of(3002, "歌曲不存在于歌单中: " + musicId);
            }
            entity.setSort(sort++);
            playlistMusicMapper.updateById(entity);
        }
    }

    private PlaylistEntity requireOwn(Long playlistId, Long userId) {
        PlaylistEntity e = playlistMapper.selectById(playlistId);
        if (e == null) throw BizException.of(3001, "歌单不存在");
        if (!userId.equals(e.getCreatorId())) throw BizException.of(3004, "无权限");
        return e;
    }

    private void refreshTrackCount(Long playlistId) {
        Long cnt = playlistMusicMapper.selectCount(
                new LambdaQueryWrapper<PlaylistMusicEntity>().eq(PlaylistMusicEntity::getPlaylistId, playlistId));
        PlaylistEntity e = playlistMapper.selectById(playlistId);
        if (e != null) { e.setTrackCount(cnt.intValue()); playlistMapper.updateById(e); }
    }

    private PlaylistVO toVO(PlaylistEntity e) {
        PlaylistVO v = new PlaylistVO();
        v.setId(e.getId()); v.setName(e.getName()); v.setCover(e.getCover());
        v.setDescription(e.getDescription()); v.setCreatorId(e.getCreatorId());
        v.setIsOfficial(e.getIsOfficial() != null && e.getIsOfficial() == 1);
        v.setSource(e.getSource()); v.setTrackCount(e.getTrackCount());
        v.setCreateTime(e.getCreateTime() == null ? null : e.getCreateTime().toString());
        return v;
    }

    private PlaylistDetailVO toDetailVO(PlaylistEntity e) {
        PlaylistDetailVO v = new PlaylistDetailVO();
        v.setId(e.getId()); v.setName(e.getName()); v.setCover(e.getCover());
        v.setDescription(e.getDescription()); v.setCreatorId(e.getCreatorId());
        v.setIsOfficial(e.getIsOfficial() != null && e.getIsOfficial() == 1);
        v.setSource(e.getSource()); v.setTrackCount(e.getTrackCount());
        v.setCreateTime(e.getCreateTime() == null ? null : e.getCreateTime().toString());
        return v;
    }

    private SearchResultVO musicToVO(MusicEntity m) {
        SearchResultVO v = new SearchResultVO();
        v.setMusicId(m.getId()); v.setName(m.getName()); v.setArtist(m.getArtist());
        v.setArtistId(m.getArtistId()); v.setAlbum(m.getAlbum()); v.setCover(m.getCover());
        v.setDuration(m.getDuration()); v.setSource(m.getSource()); v.setSourceId(m.getSourceId());
        v.setFee(m.getFee());
        return v;
    }
}
