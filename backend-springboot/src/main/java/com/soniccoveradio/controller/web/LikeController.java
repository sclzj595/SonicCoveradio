package com.soniccoveradio.controller.web;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.dto.vo.SearchPageVO;
import com.soniccoveradio.service.like.LikeService;
import lombok.RequiredArgsConstructor;
import org.springframework.web.bind.annotation.*;

import java.util.HashMap;
import java.util.Map;

@RestController
@RequestMapping("/like")
@RequiredArgsConstructor
public class LikeController {

    private final LikeService likeService;

    @GetMapping("/my")
    public Result<SearchPageVO> my(@RequestParam(defaultValue = "50") int limit,
                                   @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(likeService.list(uid, 1, limit));
    }

    @PostMapping("/{musicId}")
    public Result<Void> like(@PathVariable Long musicId,
                             @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        likeService.like(uid, musicId);
        return Result.ok(null);
    }

    @DeleteMapping("/{musicId}")
    public Result<Void> unlike(@PathVariable Long musicId,
                               @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        likeService.unlike(uid, musicId);
        return Result.ok(null);
    }

    @GetMapping("/check/{musicId}")
    public Result<Map<String, Boolean>> check(@PathVariable Long musicId,
                                              @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        Map<String, Boolean> m = new HashMap<>();
        m.put("liked", likeService.isLiked(uid, musicId));
        return Result.ok(m);
    }

    @GetMapping
    public Result<SearchPageVO> list(@RequestParam(defaultValue = "1") int page,
                                     @RequestParam(defaultValue = "20") int size,
                                     @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(likeService.list(uid, page, size));
    }
}
