package com.soniccoveradio.service.impl.playsync;

import com.fasterxml.jackson.databind.ObjectMapper;
import com.soniccoveradio.core.cache.PlaySyncCache;
import com.soniccoveradio.core.facade.PlaySyncFacade;
import com.soniccoveradio.core.websocket.WebSocketManager;
import com.soniccoveradio.dto.playsync.PushResult;
import com.soniccoveradio.dto.playsync.PushStateDTO;
import com.soniccoveradio.dto.vo.PlaySyncStateVO;
import com.soniccoveradio.entity.business.UserPlayStateEntity;
import com.soniccoveradio.mapper.business.UserDeviceMapper;
import com.soniccoveradio.mapper.business.UserPlayStateMapper;
import org.junit.jupiter.api.BeforeEach;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Nested;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.InjectMocks;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;

import java.time.LocalDateTime;

import static org.assertj.core.api.Assertions.assertThat;
import static org.mockito.ArgumentMatchers.any;
import static org.mockito.ArgumentMatchers.anyLong;
import static org.mockito.ArgumentMatchers.anyString;
import static org.mockito.ArgumentMatchers.eq;
import static org.mockito.Mockito.*;

/**
 * {@link PlaySyncFacade} 单元测试
 *
 * <p>核心覆盖：LWW（Last-Write-Wins）冲突解决逻辑
 * <ul>
 *   <li>首次 push → insert</li>
 *   <li>正常 push → updateByIdWithVersion</li>
 *   <li>过期状态 push → rejected("stale_state")</li>
 *   <li>版本冲突 push → rejected("version_conflict")</li>
 *   <li>poll 缓存命中 / 缓存未命中</li>
 *   <li>resume 排除自身设备</li>
 * </ul>
 */
@ExtendWith(MockitoExtension.class)
@DisplayName("PlaySyncFacade LWW 冲突解决")
class PlaySyncServiceImplTest {

    @Mock private UserPlayStateMapper playStateMapper;
    @Mock private UserDeviceMapper deviceMapper;
    @Mock private PlaySyncCache playSyncCache;
    @Mock private WebSocketManager webSocketManager;
    @Mock private ObjectMapper objectMapper;

    @InjectMocks
    private PlaySyncFacade playSyncFacade;

    private static final Long USER_ID = 1001L;
    private static final String DEVICE_A = "qt-aaa-desktop";
    private static final String DEVICE_B = "vue-bbb-web";

    @Nested
    @DisplayName("push() LWW 冲突解决")
    class PushLww {

        @Test
        @DisplayName("首次 push：DB 无记录 → insert + version=1")
        void firstPush_shouldInsert() throws Exception {
            // 第一次 selectById 在 doPush 中返回 null；第二次在 poll 中返回已插入的实体
            UserPlayStateEntity inserted = buildExistingState(DEVICE_A, 1L, LocalDateTime.now());
            when(playStateMapper.selectById(USER_ID)).thenReturn(null, inserted);
            when(objectMapper.writeValueAsString(any())).thenReturn("{}");

            PushStateDTO dto = buildDto(System.currentTimeMillis(), DEVICE_A);
            PushResult result = playSyncFacade.push(USER_ID, dto);

            assertThat(result.getAccepted()).isTrue();
            assertThat(result.getVersion()).isEqualTo(1L);
            verify(playStateMapper).insert(any(UserPlayStateEntity.class));
            verify(playSyncCache).evict(USER_ID);
            verify(webSocketManager).broadcast(eq(USER_ID), anyString());
        }

        @Test
        @DisplayName("正常 push：时间戳新鲜 → updateByIdWithVersion 成功")
        void freshPush_shouldUpdate() {
            UserPlayStateEntity current = buildExistingState(DEVICE_A, 3L,
                    LocalDateTime.now().minusSeconds(1));
            when(playStateMapper.selectById(USER_ID)).thenReturn(current);
            when(playStateMapper.updateByIdWithVersion(any(), eq(3L))).thenReturn(1);

            PushStateDTO dto = buildDto(System.currentTimeMillis(), DEVICE_B);
            PushResult result = playSyncFacade.push(USER_ID, dto);

            assertThat(result.getAccepted()).isTrue();
            assertThat(result.getVersion()).isEqualTo(4L);
            verify(playSyncCache).evict(USER_ID);
        }

        @Test
        @DisplayName("过期 push：clientTimestamp 比 DB updatedAt 早超过 5s → rejected")
        void stalePush_shouldReject() {
            UserPlayStateEntity current = buildExistingState(DEVICE_A, 2L,
                    LocalDateTime.now());
            when(playStateMapper.selectById(USER_ID)).thenReturn(current);

            // clientTimestamp 比 updatedAt 早 10 秒（超过 5s 容忍窗口）
            long staleTs = System.currentTimeMillis() - 10_000L;
            PushStateDTO dto = buildDto(staleTs, DEVICE_B);
            PushResult result = playSyncFacade.push(USER_ID, dto);

            assertThat(result.getAccepted()).isFalse();
            assertThat(result.getRejectReason()).isEqualTo("stale_state");
            verify(playStateMapper, never()).updateByIdWithVersion(any(), anyLong());
        }

        @Test
        @DisplayName("版本冲突 push：updateByIdWithVersion 返回 0 行 → rejected")
        void versionConflict_shouldReject() {
            UserPlayStateEntity current = buildExistingState(DEVICE_A, 5L,
                    LocalDateTime.now().minusSeconds(1));
            when(playStateMapper.selectById(USER_ID)).thenReturn(current);
            when(playStateMapper.updateByIdWithVersion(any(), eq(5L))).thenReturn(0);

            PushStateDTO dto = buildDto(System.currentTimeMillis(), DEVICE_B);
            PushResult result = playSyncFacade.push(USER_ID, dto);

            assertThat(result.getAccepted()).isFalse();
            assertThat(result.getRejectReason()).isEqualTo("version_conflict");
        }

        @Test
        @DisplayName("容忍窗口内 push：clientTimestamp 比 updatedAt 早 3s（<5s）→ accepted")
        void withinTolerance_shouldAccept() {
            UserPlayStateEntity current = buildExistingState(DEVICE_A, 1L,
                    LocalDateTime.now());
            when(playStateMapper.selectById(USER_ID)).thenReturn(current);
            when(playStateMapper.updateByIdWithVersion(any(), eq(1L))).thenReturn(1);

            // clientTimestamp 比 updatedAt 早 3 秒（在 5s 容忍窗口内）
            long withinToleranceTs = System.currentTimeMillis() - 3_000L;
            PushStateDTO dto = buildDto(withinToleranceTs, DEVICE_B);
            PushResult result = playSyncFacade.push(USER_ID, dto);

            assertThat(result.getAccepted()).isTrue();
        }
    }

    @Nested
    @DisplayName("poll() 缓存逻辑")
    class PollCache {

        @Test
        @DisplayName("缓存命中 → 不查 DB")
        void cacheHit_shouldNotQueryDb() {
            PlaySyncStateVO cached = PlaySyncStateVO.builder().musicId(42L).build();
            when(playSyncCache.get(USER_ID)).thenReturn(cached);

            PlaySyncStateVO result = playSyncFacade.poll(USER_ID);

            assertThat(result).isSameAs(cached);
            verify(playStateMapper, never()).selectById(anyLong());
        }

        @Test
        @DisplayName("缓存未命中 → 查 DB 并回填缓存")
        void cacheMiss_shouldQueryDbAndFillCache() {
            when(playSyncCache.get(USER_ID)).thenReturn(null);
            UserPlayStateEntity entity = buildExistingState(DEVICE_A, 1L, LocalDateTime.now());
            when(playStateMapper.selectById(USER_ID)).thenReturn(entity);

            PlaySyncStateVO result = playSyncFacade.poll(USER_ID);

            assertThat(result).isNotNull();
            assertThat(result.getMusicId()).isEqualTo(42L);
            verify(playSyncCache).put(eq(USER_ID), any(PlaySyncStateVO.class));
        }

        @Test
        @DisplayName("DB 无记录 → 返回 null")
        void noRecord_shouldReturnNull() {
            when(playSyncCache.get(USER_ID)).thenReturn(null);
            when(playStateMapper.selectById(USER_ID)).thenReturn(null);

            PlaySyncStateVO result = playSyncFacade.poll(USER_ID);

            assertThat(result).isNull();
        }
    }

    @Nested
    @DisplayName("resume() 排除自身设备")
    class ResumeExclude {

        @Test
        @DisplayName("排除自身设备 → 返回 null")
        void excludeSelfDevice_shouldReturnNull() {
            UserPlayStateEntity entity = buildExistingState(DEVICE_A, 1L, LocalDateTime.now());
            when(playStateMapper.selectById(USER_ID)).thenReturn(entity);

            PlaySyncStateVO result = playSyncFacade.resume(USER_ID, DEVICE_A);

            assertThat(result).isNull();
        }

        @Test
        @DisplayName("其他设备状态 → 返回状态")
        void otherDeviceState_shouldReturn() {
            UserPlayStateEntity entity = buildExistingState(DEVICE_A, 1L, LocalDateTime.now());
            when(playStateMapper.selectById(USER_ID)).thenReturn(entity);

            PlaySyncStateVO result = playSyncFacade.resume(USER_ID, DEVICE_B);

            assertThat(result).isNotNull();
            assertThat(result.getActiveDeviceId()).isEqualTo(DEVICE_A);
        }
    }

    // ====== 辅助方法 ======

    private PushStateDTO buildDto(long clientTimestamp, String deviceId) {
        PushStateDTO dto = new PushStateDTO();
        dto.setMusicId(42L);
        dto.setPositionMs(120_000L);
        dto.setDurationMs(240_000L);
        dto.setIsPlaying(true);
        dto.setPlayMode("order");
        dto.setDeviceId(deviceId);
        dto.setDeviceName("test-device");
        dto.setMusicName("Test Song");
        dto.setArtist("Test Artist");
        dto.setCoverUrl("http://example.com/cover.jpg");
        dto.setClientTimestamp(clientTimestamp);
        return dto;
    }

    private UserPlayStateEntity buildExistingState(String deviceId, long version, LocalDateTime updatedAt) {
        UserPlayStateEntity e = new UserPlayStateEntity();
        e.setUserId(USER_ID);
        e.setMusicId(42L);
        e.setPositionMs(60_000L);
        e.setDurationMs(240_000L);
        e.setIsPlaying(0);
        e.setPlayMode("loop");
        e.setDeviceId(deviceId);
        e.setDeviceName("existing-device");
        e.setVersion(version);
        e.setUpdatedAt(updatedAt);
        return e;
    }
}
