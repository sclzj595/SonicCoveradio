package com.soniccoveradio.controller.web;

import com.alibaba.fastjson2.JSONObject;
import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.service.netease.NeteaseService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.RequestHeader;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RequestParam;
import org.springframework.web.bind.annotation.RestController;

/**
 * 推荐/发现 Controller
 *   全部路由归属 /recommend 前缀，统一命名
 */
@Slf4j
@RestController
@RequestMapping("/recommend")
@RequiredArgsConstructor
public class RecommendController {

    private final NeteaseService neteaseService;

    private Long resolveUserId(Long headerFallback) {
        return UserContext.getUserIdOr(headerFallback);
    }

    /** 首页发现（Section[] 聚合） */
    @GetMapping("/home")
    public Result<JSONObject> home(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long userId = resolveUserId(headerUid);
        if (userId == null || userId <= 0) {
            userId = 0L; // 未登录用户，Node 层用 globalCookie 兜底
        }
        return Result.ok(neteaseService.recommendHome(userId));
    }

    /** 每日推荐歌曲（需登录） */
    @GetMapping("/daily")
    public Result<JSONObject> daily(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        return Result.ok(neteaseService.recommendDaily(requireUserId(headerUid)));
    }

    /** 相似歌曲 */
    @GetMapping("/similar")
    public Result<JSONObject> similar(@RequestParam("songId") Long songId,
                                      @RequestParam(value = "limit", required = false) Integer limit) {
        return Result.ok(neteaseService.recommendSimilar(songId, limit));
    }

    /** 相似歌单 */
    @GetMapping("/simiPlaylist")
    public Result<JSONObject> simiPlaylist(@RequestParam("playlistId") Long playlistId,
                                           @RequestParam(value = "limit", required = false) Integer limit) {
        return Result.ok(neteaseService.recommendSimiPlaylist(playlistId, limit));
    }

    /** 排行榜列表 */
    @GetMapping("/toplist")
    public Result<JSONObject> toplist() {
        return Result.ok(neteaseService.recommendToplist());
    }

    /** 排行榜详情（含歌曲） */
    @GetMapping("/toplist/detail")
    public Result<JSONObject> toplistDetail(@RequestParam("id") Long toplistId) {
        return Result.ok(neteaseService.recommendToplistDetail(toplistId));
    }

    /** 歌单分类 */
    @GetMapping("/categories")
    public Result<JSONObject> categories() {
        return Result.ok(neteaseService.recommendCategories());
    }

    private Long requireUserId(Long headerFallback) {
        Long uid = resolveUserId(headerFallback);
        if (uid == null || uid <= 0) {
            throw new IllegalArgumentException("user login required for this endpoint");
        }
        return uid;
    }
}
