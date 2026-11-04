package com.soniccoveradio.controller.common;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.entity.netease.UserImportRecordEntity;
import com.soniccoveradio.mapper.netease.UserImportRecordMapper;
import com.soniccoveradio.service.netease.NeteaseSyncService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.web.bind.annotation.*;

import java.util.HashMap;
import java.util.Map;

/**
 * 网易云歌单同步 Controller
 *
 * <p>路径前缀：{@code /netease/sync}（最终为 {@code /api/netease/sync/*}）
 *
 * <p>接口：
 * <ul>
 *   <li>POST /sync/playlists    — 触发同步（异步）</li>
 *   <li>GET  /sync/records/{id} — 查同步进度</li>
 *   <li>GET  /sync/latest       — 查当前用户最近一次同步</li>
 * </ul>
 */
@Slf4j
@RestController
@RequestMapping("/netease/sync")
@RequiredArgsConstructor
public class NeteaseSyncController {

    private final NeteaseSyncService neteaseSyncService;
    private final UserImportRecordMapper userImportRecordMapper;

    @PostMapping("/playlists")
    public Result<Map<String, Object>> triggerSync(
            @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        if (uid == null)
            throw new IllegalArgumentException("missing user identity");
        return Result.ok(neteaseSyncService.triggerSyncUserPlaylists(uid));
    }

    @GetMapping("/records/{recordId}")
    public Result<Map<String, Object>> getRecord(@PathVariable Long recordId) {
        UserImportRecordEntity r = userImportRecordMapper.selectById(recordId);
        if (r == null)
            return Result.fail(404, "record not found");
        return Result.ok(toMap(r));
    }

    @GetMapping("/latest")
    public Result<Map<String, Object>> getLatest(
            @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        LambdaQueryWrapper<UserImportRecordEntity> w = new LambdaQueryWrapper<>();
        w.eq(UserImportRecordEntity::getUserId, uid)
                .eq(UserImportRecordEntity::getSource, "netease")
                .orderByDesc(UserImportRecordEntity::getCreateTime)
                .last("LIMIT 1");
        UserImportRecordEntity r = userImportRecordMapper.selectOne(w);
        if (r == null)
            return Result.ok(new HashMap<>());
        return Result.ok(toMap(r));
    }

    private Map<String, Object> toMap(UserImportRecordEntity r) {
        Map<String, Object> m = new HashMap<>();
        m.put("recordId", r.getId());
        m.put("status", r.getStatus());
        m.put("total", r.getTotal());
        m.put("successCount", r.getSuccessCount());
        m.put("failedCount", r.getFailedCount());
        m.put("errorMsg", r.getErrorMsg());
        m.put("startTime", r.getStartTime() == null ? null : r.getStartTime().toString());
        m.put("finishTime", r.getFinishTime() == null ? null : r.getFinishTime().toString());
        return m;
    }
}
