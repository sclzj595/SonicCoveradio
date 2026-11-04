package com.soniccoveradio.controller.web;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.exception.BizException;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.dto.playlist.CreatePlaylistDTO;
import com.soniccoveradio.dto.vo.PlaylistDetailVO;
import com.soniccoveradio.dto.vo.PlaylistVO;
import com.soniccoveradio.service.playlist.PlaylistService;
import lombok.RequiredArgsConstructor;
import org.springframework.web.bind.annotation.*;

import javax.validation.Valid;
import java.util.List;
import java.util.Map;

@RestController
@RequestMapping("/playlist")
@RequiredArgsConstructor
public class PlaylistController {

    private final PlaylistService playlistService;

    @PostMapping
    public Result<PlaylistVO> create(@Valid @RequestBody CreatePlaylistDTO dto,
                                     @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(playlistService.create(uid, dto));
    }

    @PutMapping("/{id}")
    public Result<PlaylistVO> update(@PathVariable Long id,
                                     @RequestParam(required = false) String name,
                                     @RequestParam(required = false) String cover,
                                     @RequestParam(required = false) String description,
                                     @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(playlistService.update(id, uid, name, cover, description));
    }

    @DeleteMapping("/{id}")
    public Result<Void> delete(@PathVariable Long id,
                               @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        playlistService.delete(id, uid);
        return Result.ok(null);
    }

    @GetMapping("/{id}")
    public Result<PlaylistDetailVO> detail(@PathVariable Long id) {
        return Result.ok(playlistService.detail(id));
    }

    @GetMapping
    public Result<List<PlaylistVO>> list(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(playlistService.list(uid));
    }

    /** Qt 客户端兼容别名：GET /playlist/my → 等同于 GET /playlist */
    @GetMapping("/my")
    public Result<List<PlaylistVO>> listMy(@RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(playlistService.list(uid));
    }

    @PostMapping("/{id}/tracks/{musicId}")
    public Result<Void> addTrack(@PathVariable Long id, @PathVariable Long musicId,
                                 @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        playlistService.addTrack(id, uid, musicId);
        return Result.ok(null);
    }

    @DeleteMapping("/{id}/tracks/{musicId}")
    public Result<Void> removeTrack(@PathVariable Long id, @PathVariable Long musicId,
                                    @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        playlistService.removeTrack(id, uid, musicId);
        return Result.ok(null);
    }

    @PostMapping("/{id}/tracks/reorder")
    public Result<Void> reorderTracks(@PathVariable Long id,
                                      @RequestBody Map<String, List<Long>> body,
                                      @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        List<Long> trackIds = body.get("trackIds");
        if (trackIds == null || trackIds.isEmpty()) {
            throw BizException.of(400, "trackIds 不能为空");
        }
        playlistService.reorderTracks(id, uid, trackIds);
        return Result.ok(null);
    }
}
