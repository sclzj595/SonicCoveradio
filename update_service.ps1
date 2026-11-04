$content = @"
package com.soniccoveradio.service.impl.playsync;

import com.soniccoveradio.core.cache.PlaySyncCache;
import com.soniccoveradio.core.websocket.WebSocketManager;
import com.soniccoveradio.dto.playsync.PushResult;
import com.soniccoveradio.dto.playsync.PushStateDTO;
import com.soniccoveradio.dto.vo.DeviceVO;
import com.soniccoveradio.dto.vo.PlaySyncStateVO;
import com.soniccoveradio.entity.business.UserDeviceEntity;
import com.soniccoveradio.entity.business.UserPlayStateEntity;
import com.soniccoveradio.mapper.business.UserDeviceMapper;
import com.soniccoveradio.mapper.business.UserPlayStateMapper;
import com.soniccoveradio.service.playsync.PlaySyncService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Service;

import java.time.LocalDateTime;
import java.time.ZoneId;
import java.util.List;
import java.util.stream.Collectors;

@Slf4j
@Service
@RequiredArgsConstructor
public class PlaySyncServiceImpl implements PlaySyncService {

    private final UserPlayStateMapper playStateMapper;
    private final UserDeviceMapper deviceMapper;
    private final PlaySyncCache playSyncCache;
    private final WebSocketManager webSocketManager;

    private static final long LWW_TOLERANCE_MS = 5000;

    @Override
    public PushResult push(Long userId, PushStateDTO dto) {
        UserPlayStateEntity current = playStateMapper.selectById(userId);

        if (current == null) {
            UserPlayStateEntity newState = buildEntity(userId, dto);
            newState.setVersion(1L);
            playStateMapper.insert(newState);
            playSyncCache.evict(userId);
            broadcastState(userId, toVO(newState));
            log.debug("[PlaySync] push first state userId={} musicId={}", userId, dto.getMusicId());
            return PushResult.accepted(1L);
        }

        if (dto.getClientTimestamp() < toMillis(current.getUpdatedAt()) - LWW_TOLERANCE_MS) {
            log.debug("[PlaySync] push rejected stale state userId={}", userId);
            return PushResult.rejected("stale_state");
        }

        UserPlayStateEntity updateState = buildEntity(userId, dto);
        int rows = playStateMapper.updateByIdWithVersion(updateState, current.getVersion());
        if (rows == 0) {
            log.debug("[PlaySync] push rejected version conflict userId={}", userId);
            return PushResult.rejected("version_conflict");
        }

        playSyncCache.evict(userId);
        PlaySyncStateVO vo = toVO(updateState);
        vo.setVersion(current.getVersion() + 1);
        broadcastState(userId, vo);
        log.debug("[PlaySync] push accepted userId={} version={}", userId, current.getVersion() + 1);
        return PushResult.accepted(current.getVersion() + 1);
    }

    private void broadcastState(Long userId, PlaySyncStateVO state) {
        try {
            String json = new com.fasterxml.jackson.databind.ObjectMapper().writeValueAsString(state);
            webSocketManager.broadcast(userId, json);
        } catch (Exception e) {
            log.warn("[PlaySync] broadcast failed: {}", e.getMessage());
        }
    }

    @Override
    public PlaySyncStateVO poll(Long userId) {
        PlaySyncStateVO cached = playSyncCache.get(userId);
        if (cached != null) {
            return cached;
        }

        UserPlayStateEntity entity = playStateMapper.selectById(userId);
        if (entity == null) {
            return null;
        }

        PlaySyncStateVO vo = toVO(entity);
        playSyncCache.put(userId, vo);
        return vo;
    }

    @Override
    public PlaySyncStateVO resume(Long userId, String excludeDeviceId) {
        UserPlayStateEntity entity = playStateMapper.selectById(userId);
        if (entity == null) {
            return null;
        }
        if (excludeDeviceId != null && excludeDeviceId.equals(entity.getDeviceId())) {
            return null;
        }
        return toVO(entity);
    }

    @Override
    public List<DeviceVO> listDevices(Long userId) {
        List<UserDeviceEntity> devices = deviceMapper.selectByUserId(userId);
        return devices.stream()
                .map(this::toDeviceVO)
                .collect(Collectors.toList());
    }

    private UserPlayStateEntity buildEntity(Long userId, PushStateDTO dto) {
        UserPlayStateEntity entity = new UserPlayStateEntity();
        entity.setUserId(userId);
        entity.setMusicId(dto.getMusicId());
        entity.setMusicName(dto.getMusicName());
        entity.setArtist(dto.getArtist());
        entity.setCoverUrl(dto.getCoverUrl());
        entity.setPositionMs(dto.getPositionMs());
        entity.setDurationMs(dto.getDurationMs());
        entity.setIsPlaying(dto.getIsPlaying() != null && dto.getIsPlaying() ? 1 : 0);
        entity.setPlayMode(dto.getPlayMode() != null ? dto.getPlayMode() : "order");
        entity.setDeviceId(dto.getDeviceId());
        entity.setDeviceName(dto.getDeviceName());
        return entity;
    }

    private PlaySyncStateVO toVO(UserPlayStateEntity entity) {
        return PlaySyncStateVO.builder()
                .musicId(entity.getMusicId())
                .name(entity.getMusicName())
                .artist(entity.getArtist())
                .coverUrl(entity.getCoverUrl())
                .positionMs(entity.getPositionMs())
                .durationMs(entity.getDurationMs())
                .isPlaying(entity.getIsPlaying() != null && entity.getIsPlaying() == 1)
                .playMode(entity.getPlayMode())
                .activeDeviceId(entity.getDeviceId())
                .activeDeviceName(entity.getDeviceName())
                .version(entity.getVersion())
                .updatedAt(toMillis(entity.getUpdatedAt()))
                .build();
    }

    private DeviceVO toDeviceVO(UserDeviceEntity entity) {
        return DeviceVO.builder()
                .deviceId(entity.getDeviceId())
                .deviceName(entity.getDeviceName())
                .platform(entity.getPlatform())
                .isOnline(entity.getIsOnline() != null && entity.getIsOnline() == 1)
                .lastSeenAt(toMillis(entity.getLastSeenAt()))
                .build();
    }

    private long toMillis(LocalDateTime dt) {
        if (dt == null) {
            return 0;
        }
        return dt.atZone(ZoneId.systemDefault()).toInstant().toEpochMilli();
    }
}
"@
Set-Content -Path "g:\GitLocal\lzjGlobalVideo\backend-springboot\src\main\java\com\soniccoveradio\service\impl\playsync\PlaySyncServiceImpl.java" -Value $content -Encoding UTF8
