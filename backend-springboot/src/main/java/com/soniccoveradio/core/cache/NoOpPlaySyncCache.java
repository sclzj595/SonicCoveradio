package com.soniccoveradio.core.cache;

import com.soniccoveradio.dto.vo.PlaySyncStateVO;
import org.springframework.boot.autoconfigure.condition.ConditionalOnProperty;
import org.springframework.stereotype.Component;

@Component
@ConditionalOnProperty(name = "vibemusic.play-sync.cache.enabled", havingValue = "false", matchIfMissing = true)
public class NoOpPlaySyncCache implements PlaySyncCache {

    @Override
    public PlaySyncStateVO get(Long userId) {
        return null;
    }

    @Override
    public void put(Long userId, PlaySyncStateVO vo) {
    }

    @Override
    public void evict(Long userId) {
    }
}
