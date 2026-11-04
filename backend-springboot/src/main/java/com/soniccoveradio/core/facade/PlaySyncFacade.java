package com.soniccoveradio.core.facade;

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
import com.fasterxml.jackson.databind.ObjectMapper;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Component;
import org.springframework.transaction.annotation.Transactional;

import java.time.LocalDateTime;
import java.time.ZoneId;
import java.util.HashMap;
import java.util.List;
import java.util.Map;
import java.util.stream.Collectors;

@Slf4j
@Component
@RequiredArgsConstructor
public class PlaySyncFacade {

    private final UserPlayStateMapper playStateMapper;
    private final UserDeviceMapper deviceMapper;
    private final PlaySyncCache playSyncCache;
    private final WebSocketManager webSocketManager;
    private final ObjectMapper objectMapper;

    private static final long LWW_TOLERANCE_MS = 5000;

    public PushResult push(Long userId, PushStateDTO dto) {
        // 在事务外预解析 musicId，避免 NumberFormatException 在 @Transactional 方法内抛出导致回滚
        Long musicId;
        try {
            musicId = dto.getMusicIdAsLong();
        } catch (Exception e) {
            log.warn("[PlaySyncFacade] invalid musicId: {}", dto.getMusicId());
            return PushResult.rejected("invalid_music_id");
        }

        PushResult result = doPush(userId, dto, musicId);
        if (result.getAccepted()) {
            PlaySyncStateVO state = poll(userId);
            if (state != null) {
                broadcastState(userId, state);
            }
        }
        return result;
    }

    @Transactional
    public PushResult doPush(Long userId, PushStateDTO dto, Long musicId) {
        UserPlayStateEntity current = playStateMapper.selectById(userId);

        if (current == null) {
            UserPlayStateEntity newState = buildEntity(userId, dto, musicId);
            newState.setVersion(1L);
            playStateMapper.insert(newState);
            updateDeviceOnline(userId, dto);
            playSyncCache.evict(userId);
            log.debug("[PlaySyncFacade] push first state userId={} musicId={}", userId, musicId);
            return PushResult.accepted(1L);
        }

        if (dto.getClientTimestamp() < toMillis(current.getUpdatedAt()) - LWW_TOLERANCE_MS) {
            log.debug("[PlaySyncFacade] push rejected stale state userId={}", userId);
            return PushResult.rejected("stale_state");
        }

        UserPlayStateEntity updateState = buildEntity(userId, dto, musicId);
        int rows = playStateMapper.updateByIdWithVersion(updateState, current.getVersion());
        if (rows == 0) {
            log.debug("[PlaySyncFacade] push rejected version conflict userId={}", userId);
            return PushResult.rejected("version_conflict");
        }

        updateDeviceOnline(userId, dto);
        playSyncCache.evict(userId);
        log.debug("[PlaySyncFacade] push accepted userId={} version={}", userId, current.getVersion() + 1);
        return PushResult.accepted(current.getVersion() + 1);
    }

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

    public List<DeviceVO> listDevices(Long userId) {
        List<UserDeviceEntity> devices = deviceMapper.selectByUserId(userId);
        return devices.stream()
                .map(this::toDeviceVO)
                .collect(Collectors.toList());
    }

    private UserPlayStateEntity buildEntity(Long userId, PushStateDTO dto, Long musicId) {
        UserPlayStateEntity entity = new UserPlayStateEntity();
        entity.setUserId(userId);
        entity.setMusicId(musicId);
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

    private void updateDeviceOnline(Long userId, PushStateDTO dto) {
        deviceMapper.upsertDevice(
                userId,
                dto.getDeviceId(),
                dto.getDeviceName(),
                dto.getPlatform(),
                1,
                LocalDateTime.now()
        );
    }

    private void broadcastState(Long userId, PlaySyncStateVO state) {
        try {
            Map<String, Object> message = new HashMap<>();
            message.put("type", "state_changed");
            message.put("data", state);
            String json = objectMapper.writeValueAsString(message);
            webSocketManager.broadcast(userId, json);
        } catch (Exception e) {
            log.warn("[PlaySyncFacade] broadcast failed: {}", e.getMessage());
        }
    }

    private long toMillis(LocalDateTime dt) {
        if (dt == null) {
            return 0;
        }
        return dt.atZone(ZoneId.systemDefault()).toInstant().toEpochMilli();
    }
}
