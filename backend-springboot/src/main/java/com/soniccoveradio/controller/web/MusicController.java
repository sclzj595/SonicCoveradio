package com.soniccoveradio.controller.web;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.dto.vo.LyricVO;
import com.soniccoveradio.dto.vo.MusicDetailVO;
import com.soniccoveradio.dto.vo.PlayUrlVO;
import com.soniccoveradio.service.music.MusicService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PathVariable;
import org.springframework.web.bind.annotation.RequestHeader;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

@Slf4j
@RestController
@RequestMapping("/music")
@RequiredArgsConstructor
public class MusicController {

    private final MusicService musicService;

    @GetMapping("/play/{musicId}")
    public Result<PlayUrlVO> play(@PathVariable("musicId") Long musicId,
                                  @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(musicService.resolvePlayUrl(musicId, uid));
    }

    @GetMapping("/play/netease/{songId}")
    public Result<PlayUrlVO> playNetease(@PathVariable("songId") Long songId,
                                         @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(musicService.resolveNeteasePlayUrl(uid, songId));
    }

    @GetMapping("/lyric/{musicId}")
    public Result<LyricVO> lyric(@PathVariable("musicId") Long musicId,
                                 @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(musicService.getLyric(musicId, uid));
    }

    @GetMapping("/detail/{musicId}")
    public Result<MusicDetailVO> detail(@PathVariable("musicId") Long musicId) {
        return Result.ok(musicService.getDetail(musicId));
    }
}