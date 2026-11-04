package com.soniccoveradio.controller.common;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.core.ratelimiter.RedisRateLimiter;
import com.soniccoveradio.dto.playsync.PushResult;
import com.soniccoveradio.dto.playsync.PushStateDTO;
import com.soniccoveradio.dto.vo.DeviceVO;
import com.soniccoveradio.dto.vo.PlaySyncStateVO;
import com.soniccoveradio.service.playsync.PlaySyncService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.validation.annotation.Validated;
import org.springframework.web.bind.annotation.*;

import javax.validation.Valid;
import java.util.List;

@Slf4j
@RestController
@RequestMapping("/v1/sync")
@RequiredArgsConstructor
@Validated
public class PlaySyncController {

    private final PlaySyncService playSyncService;
    private final RedisRateLimiter rateLimiter;

    @PostMapping("/push")
    public Result<Object> push(@Valid @RequestBody PushStateDTO dto,
                               @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        if (!rateLimiter.tryAcquire("sync:push:" + uid, 30, 60)) {
            return Result.fail(429, "请求过于频繁，请稍后重试");
        }
        PushResult result = playSyncService.push(uid, dto);
        if (result.getAccepted()) {
            return Result.ok(result);
        }
        return Result.fail(40901, result.getRejectReason());
    }

    @GetMapping("/poll")
    public Result<PlaySyncStateVO> poll(
            @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        PlaySyncStateVO state = playSyncService.poll(uid);
        return Result.ok(state);
    }

    @GetMapping("/resume")
    public Result<PlaySyncStateVO> resume(
            @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid,
            @RequestHeader(value = "X-Device-Id", required = false) String deviceId) {
        Long uid = UserContext.getUserIdOr(headerUid);
        PlaySyncStateVO state = playSyncService.resume(uid, deviceId);
        return Result.ok(state);
    }

    @GetMapping("/devices")
    public Result<List<DeviceVO>> devices(
            @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        List<DeviceVO> devices = playSyncService.listDevices(uid);
        return Result.ok(devices);
    }
}