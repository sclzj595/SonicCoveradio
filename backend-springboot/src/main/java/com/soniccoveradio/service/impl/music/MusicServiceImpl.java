package com.soniccoveradio.service.impl.music;

import com.alibaba.fastjson2.JSONObject;
import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.baomidou.mybatisplus.extension.service.impl.ServiceImpl;
import com.soniccoveradio.core.facade.NeteaseApiFacade;
import com.soniccoveradio.dto.vo.LyricVO;
import com.soniccoveradio.dto.vo.MusicDetailVO;
import com.soniccoveradio.dto.vo.PlayUrlVO;
import com.soniccoveradio.core.strategy.MusicSourceFactory;
import com.soniccoveradio.core.strategy.MusicSourceStrategy;
import com.soniccoveradio.entity.business.MusicEntity;
import com.soniccoveradio.mapper.business.MusicMapper;
import com.soniccoveradio.service.music.MusicService;
import com.soniccoveradio.service.search.SearchService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;
import org.springframework.transaction.support.TransactionSynchronization;
import org.springframework.transaction.support.TransactionSynchronizationManager;

/**
 * {@link MusicService} 默认实现
 *
 * <p>组合 MusicSourceFactory（播放）+ NeteaseApiFacade（歌词/播放地址代理），
 * 遵循单一职责原则，不做 god object。
 */
@Slf4j
@Service
@RequiredArgsConstructor
public class MusicServiceImpl extends ServiceImpl<MusicMapper, MusicEntity> implements MusicService {

    private final MusicSourceFactory musicSourceFactory;
    private final NeteaseApiFacade facade;
    private final SearchService searchService;

    @Override
    public PlayUrlVO resolvePlayUrl(Long musicId, Long platformUserId) {
        MusicEntity music = getById(musicId);
        if (music == null) {
            throw new IllegalArgumentException("music not found: " + musicId);
        }
        MusicSourceStrategy strategy = musicSourceFactory.get(music);
        return strategy.resolve(music, platformUserId);
    }

    @Override
    public PlayUrlVO resolveNeteasePlayUrl(Long platformUserId, Long songId) {
        JSONObject data = facade.songUrl(platformUserId, songId, null);

        PlayUrlVO vo = new PlayUrlVO();
        vo.setSource("netease");
        vo.setUrl(data.getString("url"));
        vo.setBr(data.getInteger("br"));
        vo.setType(data.getString("type"));
        vo.setSize(data.getLong("size"));
        vo.setLevel(data.getString("level"));

        boolean isTrial = data.getBooleanValue("trial");
        vo.setTrial(isTrial);

        String nodeReason = data.getString("reason");
        if (nodeReason != null && !nodeReason.isEmpty() && vo.getUrl() == null) {
            vo.setReason(nodeReason);
        }

        if (isTrial) {
            vo.setTag("trial");
            if (vo.getReason() == null) vo.setReason("trial_only");
        } else if (vo.getUrl() == null && vo.getReason() == null) {
            vo.setReason("no_license");
        } else {
            vo.setTag("free");
        }

        return vo;
    }

    @Override
    public LyricVO getLyric(Long musicId, Long platformUserId) {
        MusicEntity music = getById(musicId);
        if (music == null) {
            throw new IllegalArgumentException("music not found: " + musicId);
        }
        // DB 有缓存 → 直接返回
        if (music.getLyric() != null && !music.getLyric().isEmpty()) {
            return LyricVO.of(musicId, music.getLyric(), null, null);
        }
        // 只有网易云源可拉取在线歌词
        if (!"netease".equals(music.getSource()) || music.getSourceId() == null) {
            return LyricVO.empty(musicId);
        }
        // 调 NeteaseApiFacade 拉取并缓存
        // Node 中间层返回扁平结构 { lyric, tlyric, yrc, source }
        // （对标 Mineradio /api/lyric，已将 body.lrc.lyric 展开为顶层 lyric）
        try {
            JSONObject data = facade.lyric(platformUserId, Long.parseLong(music.getSourceId()));
            String lrc = extract(data, "lyric");
            if (lrc == null || lrc.isEmpty()) {
                return LyricVO.empty(musicId);
            }
            // 缓存到 DB（下次直接返回）
            music.setLyric(lrc);
            updateById(music);
            log.debug("[MusicService] lyric cached for musicId={}", musicId);
            String tlyric = extract(data, "tlyric");
            String yrc = extract(data, "yrc");
            return LyricVO.of(musicId, lrc, tlyric, yrc);
        } catch (Exception e) {
            log.warn("[MusicService] lyric fetch failed musicId={}: {}", musicId, e.getMessage());
            return LyricVO.empty(musicId);
        }
    }

    @Override
    public MusicDetailVO getDetail(Long musicId) {
        MusicEntity music = getById(musicId);
        if (music == null) {
            throw new IllegalArgumentException("music not found: " + musicId);
        }
        MusicDetailVO vo = new MusicDetailVO();
        vo.setMusicId(music.getId());
        vo.setName(music.getName());
        vo.setArtist(music.getArtist());
        vo.setArtistId(music.getArtistId());
        vo.setAlbum(music.getAlbum());
        vo.setCover(music.getCover());
        vo.setDuration(music.getDuration());
        vo.setSource(music.getSource());
        vo.setSourceId(music.getSourceId());
        vo.setFee(music.getFee());
        vo.setLyric(music.getLyric());
        return vo;
    }

    /** 按 JSONPath 简写提取嵌套字段，无则返回 null */
    private static String extract(JSONObject json, String path) {
        // 仅支持两级："lrc.lyric" → json.lrc.lyric
        String[] parts = path.split("\\.");
        Object cur = json;
        for (String p : parts) {
            if (!(cur instanceof JSONObject)) {
                return null;
            }
            cur = ((JSONObject) cur).get(p);
        }
        return cur == null ? null : String.valueOf(cur);
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public MusicEntity upsertBySource(String source, String sourceId, String name, String artist,
                                      String album, String cover, Integer duration, Integer fee) {
        if (source == null || sourceId == null) {
            throw new IllegalArgumentException("source and sourceId required");
        }
        LambdaQueryWrapper<MusicEntity> w = new LambdaQueryWrapper<>();
        w.eq(MusicEntity::getSource, source)
                .eq(MusicEntity::getSourceId, sourceId)
                .last("LIMIT 1");
        MusicEntity existing = getOne(w);
        if (existing != null) {
            // 更新展示字段（不动 audio_url，避免覆盖自有音源）
            boolean dirty = false;
            if (name != null && !name.equals(existing.getName())) { existing.setName(name); dirty = true; }
            if (artist != null && !artist.equals(existing.getArtist())) { existing.setArtist(artist); dirty = true; }
            if (album != null && !album.equals(existing.getAlbum())) { existing.setAlbum(album); dirty = true; }
            if (cover != null && !cover.equals(existing.getCover())) { existing.setCover(cover); dirty = true; }
            if (duration != null && !duration.equals(existing.getDuration())) { existing.setDuration(duration); dirty = true; }
            if (fee != null && !fee.equals(existing.getFee())) { existing.setFee(fee); dirty = true; }
            if (dirty) {
                updateById(existing);
            }
            // 延迟到事务提交后再写 Redis，避免事务回滚导致 DB/Redis 不一致
            TransactionSynchronizationManager.registerSynchronization(new TransactionSynchronization() {
                @Override
                public void afterCommit() {
                    searchService.syncDoc(existing.getId());
                }
            });
            return existing;
        }
        MusicEntity e = new MusicEntity();
        e.setName(name);
        e.setArtist(artist);
        e.setAlbum(album);
        e.setCover(cover);
        e.setDuration(duration == null ? 0 : duration);
        e.setFee(fee == null ? 0 : fee);
        e.setSource(source);
        e.setSourceId(sourceId);
        save(e);
        log.debug("[MusicService] upsert new music source={} sourceId={} id={}", source, sourceId, e.getId());
        // 延迟到事务提交后再写 Redis，避免事务回滚导致 DB/Redis 不一致
        TransactionSynchronizationManager.registerSynchronization(new TransactionSynchronization() {
            @Override
            public void afterCommit() {
                searchService.syncDoc(e.getId());
            }
        });
        return e;
    }
}
