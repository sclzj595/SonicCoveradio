package com.soniccoveradio.service.search;

import com.soniccoveradio.dto.vo.SearchPageVO;

/**
 * 搜索服务（RedisSearch）
 *
 * <p>职责：检索 + 索引重建。底层 RedisSearch 命令由
 * {@link com.soniccoveradio.core.facade.RedisSearchFacade} 封装，本接口只做业务编排。
 */
public interface SearchService {

    /**
     * 关键词搜索
     *
     * @param keywords 关键词
     * @param page     页码（从 1 开始）
     * @param size     每页条数
     */
    SearchPageVO search(String keywords, int page, int size);

    /**
     * 全量重建索引（从 MySQL music 表重新同步到 RedisSearch）
     *
     * @return 同步文档数
     */
    int rebuildIndex();

    /**
     * 单条 music 变更后增量同步索引（供 MusicService upsert 后回调）
     */
    void syncDoc(Long musicId);
}
