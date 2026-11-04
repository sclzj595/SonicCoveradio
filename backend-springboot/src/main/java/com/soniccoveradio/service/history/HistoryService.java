package com.soniccoveradio.service.history;

import com.soniccoveradio.dto.vo.HistoryVO;
import com.soniccoveradio.dto.vo.SearchPageVO;

import java.util.List;

public interface HistoryService {
    void record(Long userId, Long musicId);
    SearchPageVO list(Long userId, int page, int size);
    List<HistoryVO> recent(Long userId, int limit);
    Long resolveMusicId(Long musicId, String musicName, String artist, String coverUrl, Long durationMs);
}
