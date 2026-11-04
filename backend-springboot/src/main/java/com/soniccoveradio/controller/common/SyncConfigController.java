package com.soniccoveradio.controller.common;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.service.sync.SyncConfigService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.web.bind.annotation.*;

import java.util.Map;

/**
 * 用户同步配置控制器
 *
 * GET  /sync/config    → 获取同步项开关
 * PUT  /sync/config    → 更新同步项开关
 */
@Slf4j
@RestController
@RequestMapping("/sync")
@RequiredArgsConstructor
public class SyncConfigController {

    private final SyncConfigService syncConfigService;

    @GetMapping("/config")
    public Result<Map<String, Object>> getConfig(
            @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        return Result.ok(syncConfigService.getConfig(uid));
    }

    @PutMapping("/config")
    public Result<Void> updateConfig(@RequestBody Map<String, Object> body,
                                     @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        syncConfigService.updateConfig(uid, body);
        return Result.ok(null);
    }
}
