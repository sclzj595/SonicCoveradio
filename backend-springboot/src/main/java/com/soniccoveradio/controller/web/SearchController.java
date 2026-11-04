package com.soniccoveradio.controller.web;

import com.alibaba.fastjson2.JSONObject;
import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.core.facade.NeteaseApiFacade;
import com.soniccoveradio.dto.vo.SearchPageVO;
import com.soniccoveradio.service.search.SearchHistoryService;
import com.soniccoveradio.service.search.SearchService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.web.bind.annotation.*;

import java.util.List;

@Slf4j
@RestController
@RequestMapping("/search")
@RequiredArgsConstructor
public class SearchController {

    private final SearchService searchService;
    private final SearchHistoryService searchHistoryService;
    private final NeteaseApiFacade neteaseApiFacade;

    @GetMapping
    public Result<SearchPageVO> search(@RequestParam("keywords") String keywords,
                                       @RequestParam(value = "page", defaultValue = "1") int page,
                                       @RequestParam(value = "size", defaultValue = "20") int size) {
        // 自动记录搜索历史
        try {
            Long userId = UserContext.getUserId();
            if (userId != null) {
                String terminal = UserContext.getTerminal();
                searchHistoryService.save(userId, keywords, terminal != null && !terminal.isEmpty() ? terminal : "web");
            }
        } catch (Exception e) {
            log.warn("[SearchController] save search history failed: {}", e.getMessage());
        }
        return Result.ok(searchService.search(keywords, page, size));
    }


    @GetMapping("/hot")
    public Result<?> hotSearch() {
        try {
            JSONObject result = neteaseApiFacade.publicHotSearch();
            return Result.ok(result);
        } catch (Exception e) {
            log.warn("[SearchController] hot search failed: {}", e.getMessage());
            return Result.ok(new Object[0]);
        }
    }

    // ——— 搜索联想词 ———
    @GetMapping("/suggest")
    public Result<JSONObject> suggest(@RequestParam("keywords") String keywords) {
        try {
            JSONObject result = neteaseApiFacade.searchSuggest(keywords);
            return Result.ok(result);
        } catch (Exception e) {
            log.warn("[SearchController] suggest failed: {}", e.getMessage());
            return Result.ok(new JSONObject());
        }
    }

    // ——— 搜索历史 ———
    @GetMapping("/history")
    public Result<List<String>> listHistory(@RequestParam(value = "limit", defaultValue = "30") int limit) {
        Long userId = UserContext.getUserId();
        return Result.ok(searchHistoryService.listHistory(userId, Math.min(limit, 50)));
    }

    @PostMapping("/history")
    public Result<?> saveHistory(@RequestParam("keyword") String keyword) {
        Long userId = UserContext.getUserId();
        if (userId == null) {
            return Result.fail(1005, "未登录");
        }
        try {
            String terminal = UserContext.getTerminal();
            searchHistoryService.save(userId, keyword, terminal != null && !terminal.isEmpty() ? terminal : "web");
            return Result.ok((Void) null);
        } catch (Exception e) {
            log.error("[SearchController] saveHistory failed, userId={}, keyword={}", userId, keyword, e);
            return Result.fail(500, "保存搜索历史失败");
        }
    }

    @DeleteMapping("/history")
    public Result<?> clearHistory() {
        Long userId = UserContext.getUserId();
        if (userId == null) {
            return Result.fail(1005, "未登录");
        }
        searchHistoryService.clearAll(userId);
        return Result.ok((Void) null);
    }

    @DeleteMapping("/history/{keyword}")
    public Result<?> deleteHistory(@PathVariable String keyword) {
        Long userId = UserContext.getUserId();
        if (userId == null) {
            return Result.fail(1005, "未登录");
        }
        searchHistoryService.deleteOne(userId, keyword);
        return Result.ok((Void) null);
    }

}
