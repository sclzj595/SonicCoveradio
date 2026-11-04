package com.soniccoveradio.controller.common;

import com.alibaba.fastjson2.JSONObject;
import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.service.netease.NeteaseService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestHeader;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RequestParam;
import org.springframework.web.bind.annotation.RestController;

@Slf4j
@RestController
@RequestMapping("/netease")
@RequiredArgsConstructor
public class NeteaseController {

    private final NeteaseService neteaseService;

    private Long resolveUserId(Long headerFallback) {
        Long uid = UserContext.getUserIdOr(headerFallback);
        return uid;
    }

    @PostMapping("/qr/key")
    public Result<JSONObject> qrKey(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long userId = resolveUserId(headerUid);
        return Result.ok(neteaseService.qrKey(userId));
    }

    @GetMapping("/qr/create")
    public Result<JSONObject> qrCreate(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long userId = resolveUserId(headerUid);
        return Result.ok(neteaseService.qrCreate(userId));
    }

    @GetMapping("/qr/check")
    public Result<JSONObject> qrCheck(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid,
                                      @RequestParam(value = "unikey", required = false) String unikey) {
        Long userId = resolveUserId(headerUid);
        if (unikey == null || unikey.isEmpty()) {
            return Result.fail(400, "unikey is required for qr/check");
        }
        JSONObject result = neteaseService.qrCheck(unikey, userId);
        if (result.getIntValue("code") == 4004) {
            return Result.fail(4004, result.getString("message"));
        }
        return Result.ok(result);
    }

    @GetMapping("/search")
    public Result<JSONObject> search(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid,
                                     @RequestParam("keywords") String keywords,
                                     @RequestParam(value = "limit", required = false) Integer limit) {
        return Result.ok(neteaseService.search(requireUserId(headerUid), keywords, limit));
    }

    @GetMapping("/search/hot")
    public Result<JSONObject> hotSearch(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        return Result.ok(neteaseService.hotSearch(requireUserId(headerUid)));
    }

    @GetMapping("/song/url")
    public Result<JSONObject> songUrl(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid,
                                      @RequestParam("id") Long songId,
                                      @RequestParam(value = "quality", required = false) String quality) {
        return Result.ok(neteaseService.songUrl(requireUserId(headerUid), songId, quality));
    }

    @GetMapping("/lyric")
    public Result<JSONObject> lyric(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid,
                                    @RequestParam("id") Long songId) {
        return Result.ok(neteaseService.lyric(requireUserId(headerUid), songId));
    }

    @GetMapping("/playlist/user")
    public Result<JSONObject> playlistUser(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        return Result.ok(neteaseService.playlistUser(requireUserId(headerUid)));
    }

    @GetMapping("/playlist/tracks")
    public Result<JSONObject> playlistTracks(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid,
                                             @RequestParam("id") Long playlistId) {
        return Result.ok(neteaseService.playlistTracks(requireUserId(headerUid), playlistId));
    }

    @GetMapping("/bind/status")
    public Result<JSONObject> bindStatus(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        return Result.ok(neteaseService.bindStatus(requireUserId(headerUid)));
    }

    @PostMapping("/bind/unbind")
    public Result<JSONObject> bindUnbind(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        return Result.ok(neteaseService.bindUnbind(requireUserId(headerUid)));
    }

    private Long requireUserId(Long headerFallback) {
        Long uid = resolveUserId(headerFallback);
        if (uid == null || uid <= 0) {
            throw new IllegalArgumentException("missing user identity: provide JWT or X-Platform-User-Id header");
        }
        return uid;
    }
}