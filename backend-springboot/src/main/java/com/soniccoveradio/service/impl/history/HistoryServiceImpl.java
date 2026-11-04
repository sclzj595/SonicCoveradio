package com.soniccoveradio.service.impl.history;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.baomidou.mybatisplus.extension.plugins.pagination.Page;
import com.soniccoveradio.dto.vo.HistoryVO;
import com.soniccoveradio.dto.vo.SearchPageVO;
import com.soniccoveradio.entity.business.MusicEntity;
import com.soniccoveradio.entity.business.UserHistoryEntity;
import com.soniccoveradio.mapper.business.MusicMapper;
import com.soniccoveradio.mapper.business.UserHistoryMapper;
import com.soniccoveradio.service.history.HistoryService;
import com.soniccoveradio.service.music.MusicService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.time.LocalDateTime;
import java.util.*;
import java.util.stream.Collectors;

@Slf4j
@Service
@RequiredArgsConstructor
public class HistoryServiceImpl implements HistoryService {

    private final UserHistoryMapper historyMapper;
    private final MusicMapper musicMapper;
    private final MusicService musicService;

    @Override
    @Transactional
    public void record(Long userId, Long musicId) {
        if (musicId == null) return;

        LambdaQueryWrapper<UserHistoryEntity> w = new LambdaQueryWrapper<>();
        w.eq(UserHistoryEntity::getUserId, userId)
                .eq(UserHistoryEntity::getMusicId, musicId)
                .ge(UserHistoryEntity::getPlayTime, LocalDateTime.now().toLocalDate().atStartOfDay())
                .last("LIMIT 1");
        UserHistoryEntity exist = historyMapper.selectOne(w);
        if (exist != null) {
            exist.setPlayTime(LocalDateTime.now());
            exist.setPlayCount((exist.getPlayCount() == null ? 0 : exist.getPlayCount()) + 1);
            historyMapper.updateById(exist);
        } else {
            UserHistoryEntity e = new UserHistoryEntity();
            e.setUserId(userId); e.setMusicId(musicId);
            e.setPlayTime(LocalDateTime.now()); e.setPlayCount(1);
            historyMapper.insert(e);
        }
    }

    @Override
    public Long resolveMusicId(Long musicId, String musicName, String artist, String coverUrl, Long durationMs) {
        if (musicMapper.selectById(musicId) != null) return musicId;

        LambdaQueryWrapper<MusicEntity> w = new LambdaQueryWrapper<>();
        w.eq(MusicEntity::getSourceId, String.valueOf(musicId)).last("LIMIT 1");
        MusicEntity music = musicMapper.selectOne(w);
        if (music != null) return music.getId();

        if (musicName != null) {
            try {
                MusicEntity newMusic = musicService.upsertBySource("netease", String.valueOf(musicId),
                        musicName, artist, null, coverUrl,
                        durationMs != null ? durationMs.intValue() : null, 0);
                log.info("[History] created music record for netease sourceId={}, musicId={}", musicId, newMusic.getId());
                return newMusic.getId();
            } catch (Exception e) {
                log.warn("[History] upsert music failed for sourceId={}: {}", musicId, e.getMessage());
            }
        }

        log.warn("[History] music not found for id={}, sourceId={}", musicId, String.valueOf(musicId));
        return null;
    }

    @Override
    public SearchPageVO list(Long userId, int page, int size) {
        int p = Math.max(page, 1);
        int s = Math.min(Math.max(size, 1), 50);
        Page<UserHistoryEntity> pg = new Page<>(p, s);
        LambdaQueryWrapper<UserHistoryEntity> w = new LambdaQueryWrapper<>();
        w.eq(UserHistoryEntity::getUserId, userId).orderByDesc(UserHistoryEntity::getPlayTime);
        Page<UserHistoryEntity> result = historyMapper.selectPage(pg, w);
        return toPageVO(result, p, s);
    }

    @Override
    public List<HistoryVO> recent(Long userId, int limit) {
        Page<UserHistoryEntity> pg = new Page<>(1, Math.min(limit, 100));
        LambdaQueryWrapper<UserHistoryEntity> w = new LambdaQueryWrapper<>();
        w.eq(UserHistoryEntity::getUserId, userId).orderByDesc(UserHistoryEntity::getPlayTime);
        Page<UserHistoryEntity> result = historyMapper.selectPage(pg, w);
        return toVOList(result.getRecords(), new HashMap<>());
    }

    private SearchPageVO toPageVO(Page<UserHistoryEntity> result, int page, int size) {
        SearchPageVO sv = new SearchPageVO();
        sv.setTotal(result.getTotal()); sv.setPage(page); sv.setSize(size);
        List<UserHistoryEntity> records = result.getRecords();
        if (records.isEmpty()) { sv.setList(new ArrayList<>()); return sv; }
        Set<Long> ids = records.stream().map(UserHistoryEntity::getMusicId).collect(Collectors.toSet());
        Map<Long, MusicEntity> map = musicMapper.selectBatchIds(ids).stream()
                .collect(Collectors.toMap(MusicEntity::getId, m -> m));
        sv.setList(toVOList(records, map));
        return sv;
    }

    private List<HistoryVO> toVOList(List<UserHistoryEntity> records, Map<Long, MusicEntity> map) {
        if (records.isEmpty()) return new ArrayList<>();
        if (map.isEmpty()) {
            Set<Long> ids = records.stream().map(UserHistoryEntity::getMusicId).collect(Collectors.toSet());
            map = musicMapper.selectBatchIds(ids).stream().collect(Collectors.toMap(MusicEntity::getId, m -> m));
        }
        Map<Long, MusicEntity> mm = map;
        return records.stream().filter(r -> mm.containsKey(r.getMusicId())).map(r -> {
            MusicEntity m = mm.get(r.getMusicId());
            HistoryVO v = new HistoryVO();
            v.setMusicId(m.getId()); v.setName(m.getName()); v.setArtist(m.getArtist());
            v.setAlbum(m.getAlbum()); v.setCover(m.getCover()); v.setDuration(m.getDuration());
            v.setSource(m.getSource()); v.setSourceId(m.getSourceId()); v.setFee(m.getFee());
            v.setPlayTime(r.getPlayTime() == null ? null : r.getPlayTime().toString());
            v.setPlayCount(r.getPlayCount());
            return v;
        }).collect(Collectors.toList());
    }
}
