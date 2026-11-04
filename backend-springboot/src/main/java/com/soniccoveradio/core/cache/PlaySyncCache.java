package com.soniccoveradio.core.cache;

import com.soniccoveradio.dto.vo.PlaySyncStateVO;

public interface PlaySyncCache {

    PlaySyncStateVO get(Long userId);

    void put(Long userId, PlaySyncStateVO vo);

    void evict(Long userId);
}
