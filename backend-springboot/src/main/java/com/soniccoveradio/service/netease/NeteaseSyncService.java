package com.soniccoveradio.service.netease;

import java.util.Map;

/**
 * 网易云歌单异步同步 Service
 *
 * <p>触发时机：用户首次绑定成功 / 用户主动点击「同步歌单」/ 定时任务（每天凌晨）
 *
 * <p>执行线程：{@code neteaseSyncExecutor}（{@link com.soniccoveradio.config.AsyncConfig} 独立线程池）
 *
 * <p>核心链路：
 * <ol>
 *   <li>调 Node 中间层 /playlist/user 拉全部歌单</li>
 *   <li>对每个歌单调 /playlist/tracks 拉曲目</li>
 *   <li>逐首 upsert 到 music 表（按 source+sourceId 去重）</li>
 *   <li>歌单 upsert 到 playlist 表（按 source+sourceId 去重）</li>
 *   <li>写 playlist_music 关联（按 playlist_id+music_id 去重）</li>
 *   <li>写 user_import_record 导入记录</li>
 *   <li>更新 user_netease_bind.last_sync_status（running → success/failed）</li>
 * </ol>
 */
public interface NeteaseSyncService {

    /**
     * 异步同步用户网易云全部歌单
     *
     * @param platformUserId 平台用户 ID
     * @return 触发结果（包含 triggerId 用于后续查进度）
     */
    Map<String, Object> triggerSyncUserPlaylists(Long platformUserId);

    /**
     * 实际异步执行体（由 triggerSyncUserPlaylists 通过 @Async 调度）
     *
     * @param platformUserId 平台用户 ID
     * @param recordId       导入记录 ID（用于更新进度）
     */
    void doSyncUserPlaylists(Long platformUserId, Long recordId);
}
