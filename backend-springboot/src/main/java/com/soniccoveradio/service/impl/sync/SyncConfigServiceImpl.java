package com.soniccoveradio.service.impl.sync;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.soniccoveradio.entity.business.UserSyncConfigEntity;
import com.soniccoveradio.mapper.business.UserSyncConfigMapper;
import com.soniccoveradio.service.sync.SyncConfigService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Service;

import java.util.HashMap;
import java.util.Map;

@Slf4j
@Service
@RequiredArgsConstructor
public class SyncConfigServiceImpl implements SyncConfigService {

    private final UserSyncConfigMapper configMapper;

    @Override
    public Map<String, Object> getConfig(Long userId) {
        UserSyncConfigEntity entity = configMapper.selectOne(
                new LambdaQueryWrapper<UserSyncConfigEntity>()
                        .eq(UserSyncConfigEntity::getUserId, userId));

        Map<String, Object> result = new HashMap<>();
        if (entity == null) {
            // 返回默认全开
            result.put("syncEnabled", true);
            result.put("syncPlaylist", true);
            result.put("syncLikes", true);
            result.put("syncHistory", true);
            result.put("syncProgress", true);
            result.put("syncPreferences", true);
        } else {
            result.put("syncEnabled", entity.getSyncEnabled() == 1);
            result.put("syncPlaylist", entity.getSyncPlaylist() == 1);
            result.put("syncLikes", entity.getSyncLikes() == 1);
            result.put("syncHistory", entity.getSyncHistory() == 1);
            result.put("syncProgress", entity.getSyncProgress() == 1);
            result.put("syncPreferences", entity.getSyncPreferences() == 1);
        }
        return result;
    }

    @Override
    public void updateConfig(Long userId, Map<String, Object> config) {
        UserSyncConfigEntity entity = configMapper.selectOne(
                new LambdaQueryWrapper<UserSyncConfigEntity>()
                        .eq(UserSyncConfigEntity::getUserId, userId));

        if (entity == null) {
            entity = new UserSyncConfigEntity();
            entity.setUserId(userId);
        }

        if (config.containsKey("syncEnabled")) entity.setSyncEnabled(toInt(config.get("syncEnabled")));
        if (config.containsKey("syncPlaylist")) entity.setSyncPlaylist(toInt(config.get("syncPlaylist")));
        if (config.containsKey("syncLikes")) entity.setSyncLikes(toInt(config.get("syncLikes")));
        if (config.containsKey("syncHistory")) entity.setSyncHistory(toInt(config.get("syncHistory")));
        if (config.containsKey("syncProgress")) entity.setSyncProgress(toInt(config.get("syncProgress")));
        if (config.containsKey("syncPreferences")) entity.setSyncPreferences(toInt(config.get("syncPreferences")));

        if (entity.getId() == null) {
            configMapper.insert(entity);
        } else {
            configMapper.updateById(entity);
        }
        log.info("[SyncConfig] updated userId={}", userId);
    }

    private static int toInt(Object v) {
        if (v instanceof Boolean) return (Boolean) v ? 1 : 0;
        if (v instanceof Number) return ((Number) v).intValue() != 0 ? 1 : 0;
        return "true".equalsIgnoreCase(String.valueOf(v)) ? 1 : 0;
    }
}
