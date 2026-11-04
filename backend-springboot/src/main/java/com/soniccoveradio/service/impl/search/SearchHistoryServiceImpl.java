package com.soniccoveradio.service.impl.search;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.soniccoveradio.entity.business.SearchHistoryEntity;
import com.soniccoveradio.mapper.business.SearchHistoryMapper;
import com.soniccoveradio.service.search.SearchHistoryService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.time.LocalDateTime;
import java.util.Collections;
import java.util.List;
import java.util.stream.Collectors;

@Slf4j
@Service
@RequiredArgsConstructor
public class SearchHistoryServiceImpl implements SearchHistoryService {

    private final SearchHistoryMapper searchHistoryMapper;

    @Override
    @Transactional
    public void save(Long userId, String keyword, String source) {
        if (userId == null || keyword == null || keyword.trim().isEmpty()) return;
        keyword = keyword.trim();
        // 去重：同用户同关键词先删旧记录，再插新，保证时间最新
        searchHistoryMapper.deleteByUserAndKeyword(userId, keyword);
        SearchHistoryEntity entity = new SearchHistoryEntity();
        entity.setUserId(userId);
        entity.setKeyword(keyword);
        entity.setSource(source != null && !source.trim().isEmpty() ? source.trim() : "web");
        entity.setCreateTime(LocalDateTime.now());
        searchHistoryMapper.insert(entity);
    }

    @Override
    public List<String> listHistory(Long userId, int limit) {
        if (userId == null) return Collections.emptyList();
        if (limit <= 0) limit = 30;
        return searchHistoryMapper.selectByUserId(userId, limit).stream()
                .map(SearchHistoryEntity::getKeyword)
                .limit(limit)
                .collect(Collectors.toList());
    }

    @Override
    @Transactional
    public void clearAll(Long userId) {
        if (userId == null) return;
        searchHistoryMapper.deleteByUserId(userId);
    }

    @Override
    @Transactional
    public void deleteOne(Long userId, String keyword) {
        if (userId == null || keyword == null) return;
        searchHistoryMapper.deleteByUserAndKeyword(userId, keyword.trim());
    }
}
