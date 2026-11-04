package com.soniccoveradio.core.task;

import com.soniccoveradio.core.facade.RedisSearchFacade;
import com.soniccoveradio.service.search.SearchService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.boot.ApplicationArguments;
import org.springframework.boot.ApplicationRunner;
import org.springframework.boot.autoconfigure.condition.ConditionalOnProperty;
import org.springframework.core.annotation.Order;
import org.springframework.stereotype.Component;

/**
 * 搜索索引初始化器（对应项目结构 core/task/）
 *
 * <p>应用启动后自动检查 music_idx 是否存在：
 * <ul>
 *   <li>不存在 → 创建索引 + 从 MySQL music 表全量同步文档</li>
 *   <li>已存在 → 跳过（避免每次重启重建索引影响性能）</li>
 * </ul>
 *
 * <p>如需强制重建，调用 {@link SearchService#rebuildIndex()} 接口。
 */
@Slf4j
@Component
@RequiredArgsConstructor
@ConditionalOnProperty(name = "vibemusic.redis-search.enabled", havingValue = "true")
@Order(100)
public class SearchIndexInitializer implements ApplicationRunner {

    private final RedisSearchFacade searchFacade;
    private final SearchService searchService;

    @Override
    public void run(ApplicationArguments args) {
        try {
            if (searchFacade.indexExists()) {
                log.info("[SearchInit] index {} already exists, skip init", RedisSearchFacade.INDEX_NAME);
                return;
            }
            log.info("[SearchInit] index not found, creating and rebuilding...");
            int count = searchService.rebuildIndex();
            log.info("[SearchInit] index ready, {} docs synced", count);
        } catch (Exception e) {
            // 索引初始化失败不阻断启动（如 RedisSearch 模块未加载），搜索降级由前端兜底
            log.error("[SearchInit] index init failed, search will be unavailable: {}", e.getMessage(), e);
        }
    }
}
