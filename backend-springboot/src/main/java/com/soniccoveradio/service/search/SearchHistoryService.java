package com.soniccoveradio.service.search;

import com.soniccoveradio.entity.business.SearchHistoryEntity;

import java.util.List;

public interface SearchHistoryService {

    /** 保存搜索关键词（去重：同用户同关键词只更新 create_time） */
    void save(Long userId, String keyword, String source);

    /** 获取用户最近 N 条搜索历史 */
    List<String> listHistory(Long userId, int limit);

    /** 清空用户搜索历史 */
    void clearAll(Long userId);

    /** 删除单条历史 */
    void deleteOne(Long userId, String keyword);
}
