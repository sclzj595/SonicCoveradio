package com.soniccoveradio.service.impl.search;

import com.alibaba.fastjson2.JSONArray;
import com.alibaba.fastjson2.JSONObject;
import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.baomidou.mybatisplus.extension.plugins.pagination.Page;
import com.soniccoveradio.core.facade.NeteaseApiFacade;
import com.soniccoveradio.core.facade.RedisSearchFacade;
import com.soniccoveradio.dto.vo.SearchPageVO;
import com.soniccoveradio.dto.vo.SearchResultVO;
import com.soniccoveradio.entity.business.MusicEntity;
import com.soniccoveradio.mapper.business.MusicMapper;
import com.soniccoveradio.service.search.SearchService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Service;

import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

@Slf4j
@Service
@RequiredArgsConstructor
public class SearchServiceImpl implements SearchService {

    private final RedisSearchFacade searchFacade;
    private final MusicMapper musicMapper;
    private final NeteaseApiFacade neteaseApiFacade;

    @Override
    public SearchPageVO search(String keywords, int page, int size) {
        if (keywords == null || keywords.trim().isEmpty()) {
            SearchPageVO empty = new SearchPageVO();
            empty.setTotal(0L);
            empty.setPage(page);
            empty.setSize(size);
            empty.setList(new ArrayList<>());
            return empty;
        }
        int safePage = Math.max(page, 1);
        int safeSize = size <= 0 ? 20 : Math.min(size, 100);

        SearchPageVO vo = new SearchPageVO();
        vo.setPage(safePage);
        vo.setSize(safeSize);

        try {
            RedisSearchFacade.SearchRawResult raw = searchFacade.search(keywords.trim(), (safePage - 1) * safeSize, safeSize);
            if (raw.total > 0) {
                vo.setTotal(raw.total);
                vo.setList(toVOList(raw.docs));
                return vo;
            }
        } catch (Exception e) {
            log.warn("[SearchService] RedisSearch failed, fallback to Netease: {}", e.getMessage());
        }

        try {
            JSONObject neteaseData = neteaseApiFacade.publicSearch(keywords.trim(), safeSize);
            if (neteaseData != null) {
                JSONArray songs = neteaseData.getJSONArray("songs");
                if (songs != null && !songs.isEmpty()) {
                    vo.setTotal(neteaseData.getLongValue("total", (long) songs.size()));
                    vo.setList(toNeteaseVOList(songs));
                    return vo;
                }
            }
        } catch (Exception e) {
            log.warn("[SearchService] Netease search failed: {}", e.getMessage());
        }

        // 【三级降级】MySQL LIKE 模糊搜索（RedisSearch 和 Netease 都不可用时的最终兜底）
        // 注意：selectCount 会全表扫描，这里改为 selectList + LIMIT 1000，避免降级路径打满 DB
        try {
            LambdaQueryWrapper<MusicEntity> mysqlW = new LambdaQueryWrapper<>();
            mysqlW.like(MusicEntity::getName, keywords.trim())
                  .or().like(MusicEntity::getArtist, keywords.trim())
                  .or().like(MusicEntity::getAlbum, keywords.trim())
                  .last("LIMIT 1000");
            List<MusicEntity> mysqlResults = musicMapper.selectList(mysqlW);
            if (!mysqlResults.isEmpty()) {
                // 满载 1000 表示可能还有更多，用 1000L 标记为 "1000+"
                long total = mysqlResults.size() == 1000 ? 1000L : (long) mysqlResults.size();
                int offset = (safePage - 1) * safeSize;
                int end = Math.min(offset + safeSize, mysqlResults.size());
                List<MusicEntity> pageResults = offset < mysqlResults.size()
                        ? mysqlResults.subList(offset, end)
                        : new ArrayList<>();
                vo.setTotal(total);
                vo.setList(toMysqlVOList(pageResults));
                return vo;
            }
        } catch (Exception e) {
            log.warn("[SearchService] MySQL fallback search failed: {}", e.getMessage());
        }

        vo.setTotal(0L);
        vo.setList(new ArrayList<>());
        return vo;
    }

    @Override
    public int rebuildIndex() {
        searchFacade.dropIndex();
        searchFacade.createIndex();

        // 分页批量加载，每批 500 条，避免全量加载到内存
        final int BATCH_SIZE = 500;
        int count = 0;
        int pageNum = 1;
        while (true) {
            Page<MusicEntity> page = new Page<>(pageNum, BATCH_SIZE);
            LambdaQueryWrapper<MusicEntity> w = new LambdaQueryWrapper<>();
            Page<MusicEntity> result = musicMapper.selectPage(page, w);
            List<MusicEntity> batch = result.getRecords();
            if (batch == null || batch.isEmpty()) {
                break;
            }
            for (MusicEntity m : batch) {
                searchFacade.upsertDoc(m.getId(), toDocFields(m));
                count++;
            }
            // 不足一批说明已到末尾
            if (batch.size() < BATCH_SIZE) {
                break;
            }
            pageNum++;
        }
        log.info("[SearchService] rebuildIndex done, synced {} docs", count);
        return count;
    }

    @Override
    public void syncDoc(Long musicId) {
        if (musicId == null) {
            return;
        }
        MusicEntity m = musicMapper.selectById(musicId);
        if (m == null) {
            searchFacade.removeDoc(musicId);
            return;
        }
        searchFacade.upsertDoc(musicId, toDocFields(m));
    }

    private Map<String, String> toDocFields(MusicEntity m) {
        Map<String, String> f = new HashMap<>(8);
        f.put("name", m.getName());
        f.put("artist", m.getArtist());
        f.put("album", m.getAlbum());
        f.put("cover", m.getCover());
        f.put("duration", m.getDuration() == null ? "0" : String.valueOf(m.getDuration()));
        f.put("source", m.getSource());
        f.put("sourceId", m.getSourceId());
        f.put("fee", m.getFee() == null ? "0" : String.valueOf(m.getFee()));
        return f;
    }

    private List<SearchResultVO> toVOList(List<RedisSearchFacade.SearchRawResult.Doc> docs) {
        List<SearchResultVO> list = new ArrayList<>(docs.size());
        for (RedisSearchFacade.SearchRawResult.Doc doc : docs) {
            list.add(toVO(doc));
        }
        return list;
    }

    private SearchResultVO toVO(RedisSearchFacade.SearchRawResult.Doc doc) {
        SearchResultVO vo = new SearchResultVO();
        vo.setMusicId(parseMusicId(doc.id));
        Map<String, String> f = doc.fields;
        if (f != null) {
            vo.setName(f.get("name"));
            vo.setArtist(f.get("artist"));
            vo.setAlbum(f.get("album"));
            vo.setCover(f.get("cover"));
            vo.setDuration(parseInt(f.get("duration")));
            vo.setSource(f.get("source"));
            vo.setSourceId(f.get("sourceId"));
            vo.setFee(parseInt(f.get("fee")));
        }
        return vo;
    }

    private List<SearchResultVO> toNeteaseVOList(JSONArray songs) {
        List<SearchResultVO> list = new ArrayList<>(songs.size());
        for (int i = 0; i < songs.size(); i++) {
            JSONObject song = songs.getJSONObject(i);
            if (song == null) continue;
            SearchResultVO vo = new SearchResultVO();
            vo.setMusicId(null);
            vo.setSource("netease");
            vo.setSourceId(String.valueOf(song.getLongValue("id")));
            vo.setName(song.getString("name"));
            vo.setArtist(song.getString("artist"));
            vo.setArtistId(song.getLongValue("artistId"));
            vo.setAlbum(song.getString("album"));
            vo.setCover(song.getString("cover"));
            vo.setDuration(song.getIntValue("duration"));
            vo.setFee(song.getIntValue("fee"));
            list.add(vo);
        }
        return list;
    }

    private List<SearchResultVO> toMysqlVOList(List<MusicEntity> entities) {
        List<SearchResultVO> list = new ArrayList<>(entities.size());
        for (MusicEntity m : entities) {
            SearchResultVO vo = new SearchResultVO();
            vo.setMusicId(m.getId());
            vo.setName(m.getName());
            vo.setArtist(m.getArtist());
            vo.setAlbum(m.getAlbum());
            vo.setCover(m.getCover());
            vo.setDuration(m.getDuration());
            vo.setSource(m.getSource());
            vo.setSourceId(m.getSourceId());
            vo.setFee(m.getFee());
            list.add(vo);
        }
        return list;
    }

    private Long parseMusicId(String docId) {
        if (docId == null) {
            return null;
        }
        int idx = docId.lastIndexOf(':');
        if (idx < 0) {
            return null;
        }
        try {
            return Long.parseLong(docId.substring(idx + 1));
        } catch (NumberFormatException e) {
            return null;
        }
    }

    private Integer parseInt(String s) {
        if (s == null || s.isEmpty()) {
            return null;
        }
        try {
            return Integer.parseInt(s);
        } catch (NumberFormatException e) {
            return null;
        }
    }
}