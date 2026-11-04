package com.soniccoveradio.controller.web;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.dto.vo.HistoryVO;
import com.soniccoveradio.dto.vo.SearchPageVO;
import com.soniccoveradio.service.history.HistoryService;
import lombok.RequiredArgsConstructor;
import org.springframework.web.bind.annotation.*;

import java.util.List;
import java.util.Map;

@RestController
@RequestMapping("/history")
@RequiredArgsConstructor
public class HistoryController {

    private final HistoryService historyService;

    @PostMapping("/add")
    public Result<Void> add(@RequestBody Map<String, Object> body,
                            @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        Object musicIdObj = body.get("musicId");
        if (musicIdObj == null) {
            throw new IllegalArgumentException("musicId is required");
        }
        Long musicId;
        if (musicIdObj instanceof Long) {
            musicId = (Long) musicIdObj;
        } else if (musicIdObj instanceof String) {
            musicId = Long.parseLong((String) musicIdObj);
        } else if (musicIdObj instanceof Number) {
            musicId = ((Number) musicIdObj).longValue();
        } else {
            throw new IllegalArgumentException("musicId must be a number");
        }
        String musicName = (String) body.get("name");
        String artist = (String) body.get("artist");
        String coverUrl = (String) body.get("coverUrl");
        Object durationObj = body.get("durationMs");
        Long durationMs = null;
        if (durationObj instanceof Long) durationMs = (Long) durationObj;
        else if (durationObj instanceof Number) durationMs = ((Number) durationObj).longValue();
        else if (durationObj instanceof String) durationMs = Long.parseLong((String) durationObj);

        Long resolvedId = historyService.resolveMusicId(musicId, musicName, artist, coverUrl, durationMs);
        if (resolvedId != null) {
            historyService.record(uid, resolvedId);
        }
        return Result.ok(null);
    }

    @PostMapping("/{musicId}")
    public Result<Void> record(@PathVariable Long musicId,
                               @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        historyService.record(uid, musicId);
        return Result.ok(null);
    }

    @GetMapping
    public Result<SearchPageVO> list(@RequestParam(defaultValue = "1") int page,
                                     @RequestParam(defaultValue = "20") int size,
                                     @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(historyService.list(uid, page, size));
    }

    @GetMapping("/recent")
    public Result<List<HistoryVO>> recent(@RequestParam(defaultValue = "10") int limit,
                                          @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(historyService.recent(uid, limit));
    }
}
