package com.soniccoveradio.service.sync;

import java.util.Map;

/**
 * 用户同步配置服务
 */
public interface SyncConfigService {
    /** 获取用户同步配置 */
    Map<String, Object> getConfig(Long userId);
    /** 更新用户同步配置 */
    void updateConfig(Long userId, Map<String, Object> config);
}
