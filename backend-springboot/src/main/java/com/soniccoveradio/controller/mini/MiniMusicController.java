package com.soniccoveradio.controller.mini;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.dto.vo.LyricVO;
import com.soniccoveradio.dto.vo.MusicDetailVO;
import com.soniccoveradio.dto.vo.PlayUrlVO;
import com.soniccoveradio.service.music.MusicService;
import lombok.RequiredArgsConstructor;
import org.springframework.web.bind.annotation.*;

/** 小程序客户端音乐接口（与 Web/Qt 端保持接口对齐） */
@RestController
@RequestMapping("/mini/music")
@RequiredArgsConstructor
public class MiniMusicController {
    private final MusicService musicService;

    @GetMapping("/play/{musicId}")
    public Result<PlayUrlVO> play(@PathVariable Long musicId,
                                  @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        return Result.ok(musicService.resolvePlayUrl(musicId, UserContext.getUserIdOr(headerUid)));
    }

    @GetMapping("/play/netease/{songId}")
    public Result<PlayUrlVO> playNetease(@PathVariable Long songId,
                                         @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        return Result.ok(musicService.resolveNeteasePlayUrl(UserContext.getUserIdOr(headerUid), songId));
    }

    @GetMapping("/lyric/{musicId}")
    public Result<LyricVO> lyric(@PathVariable Long musicId,
                                 @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        return Result.ok(musicService.getLyric(musicId, UserContext.getUserIdOr(headerUid)));
    }

    @GetMapping("/detail/{musicId}")
    public Result<MusicDetailVO> detail(@PathVariable Long musicId) {
        return Result.ok(musicService.getDetail(musicId));
    }
}
