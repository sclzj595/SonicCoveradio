package com.soniccoveradio.service.impl.playsync;

import com.soniccoveradio.core.facade.PlaySyncFacade;
import com.soniccoveradio.dto.playsync.PushResult;
import com.soniccoveradio.dto.playsync.PushStateDTO;
import com.soniccoveradio.dto.vo.DeviceVO;
import com.soniccoveradio.dto.vo.PlaySyncStateVO;
import com.soniccoveradio.service.history.HistoryService;
import com.soniccoveradio.service.playsync.PlaySyncService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Service;

import java.util.List;

@Slf4j
@Service
@RequiredArgsConstructor
public class PlaySyncServiceImpl implements PlaySyncService {

    private final PlaySyncFacade playSyncFacade;
    private final HistoryService historyService;

    @Override
    public PushResult push(Long userId, PushStateDTO dto) {
        PushResult result = playSyncFacade.push(userId, dto);
        if (result.getAccepted()) {
            recordPlayHistory(userId, dto);
        }
        return result;
    }

    private void recordPlayHistory(Long userId, PushStateDTO dto) {
        try {
            Long musicId = dto.getMusicIdAsLong();
            if (musicId == null) return;
            Long resolvedId = historyService.resolveMusicId(musicId, dto.getMusicName(), dto.getArtist(), dto.getCoverUrl(), dto.getDurationMs());
            if (resolvedId != null) {
                historyService.record(userId, resolvedId);
            }
        } catch (Exception e) {
            log.warn("[PlaySync] record play history failed userId={}: {}", userId, e.getMessage());
        }
    }

    @Override
    public PlaySyncStateVO poll(Long userId) {
        return playSyncFacade.poll(userId);
    }

    @Override
    public PlaySyncStateVO resume(Long userId, String excludeDeviceId) {
        return playSyncFacade.resume(userId, excludeDeviceId);
    }

    @Override
    public List<DeviceVO> listDevices(Long userId) {
        return playSyncFacade.listDevices(userId);
    }
}
