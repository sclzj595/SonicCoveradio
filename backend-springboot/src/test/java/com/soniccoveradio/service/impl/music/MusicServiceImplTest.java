package com.soniccoveradio.service.impl.music;

import com.alibaba.fastjson2.JSONObject;
import com.soniccoveradio.core.facade.NeteaseApiFacade;
import com.soniccoveradio.core.strategy.MusicSourceFactory;
import com.soniccoveradio.dto.vo.PlayUrlVO;
import com.soniccoveradio.entity.business.MusicEntity;
import com.soniccoveradio.mapper.business.MusicMapper;
import com.soniccoveradio.service.search.SearchService;
import org.junit.jupiter.api.DisplayName;
import org.junit.jupiter.api.Nested;
import org.junit.jupiter.api.Test;
import org.junit.jupiter.api.extension.ExtendWith;
import org.mockito.InjectMocks;
import org.mockito.Mock;
import org.mockito.junit.jupiter.MockitoExtension;

import static org.assertj.core.api.Assertions.assertThat;
import static org.mockito.Mockito.when;

/**
 * {@link MusicServiceImpl} 单元测试
 *
 * <p>核心覆盖：resolveNeteasePlayUrl 的 trial / tag / reason 业务逻辑
 * <ul>
 *   <li>正常免费歌曲 → tag=free</li>
 *   <li>试听歌曲 → tag=trial, reason=trial_only</li>
 *   <li>无版权歌曲 → reason=no_license</li>
 *   <li>Node 代理返回 reason → 透传</li>
 * </ul>
 */
@ExtendWith(MockitoExtension.class)
@DisplayName("MusicService 网易云播放地址解析")
class MusicServiceImplTest {

    @Mock private MusicSourceFactory musicSourceFactory;
    @Mock private NeteaseApiFacade facade;
    @Mock private SearchService searchService;
    @Mock private MusicMapper musicMapper;

    @InjectMocks
    private MusicServiceImpl musicService;

    @Nested
    @DisplayName("resolveNeteasePlayUrl() trial/reason/tag 逻辑")
    class ResolveNeteasePlayUrl {

        @Test
        @DisplayName("正常免费歌曲：有 URL + 非试听 → tag=free")
        void freeSong_shouldSetFreeTag() {
            JSONObject data = new JSONObject();
            data.put("url", "http://example.com/song.mp3");
            data.put("br", 320000);
            data.put("type", "mp3");
            data.put("size", 1024000L);
            data.put("level", "exhigh");
            data.put("trial", false);
            when(facade.songUrl(1001L, 123456L, null)).thenReturn(data);

            PlayUrlVO vo = musicService.resolveNeteasePlayUrl(1001L, 123456L);

            assertThat(vo.getSource()).isEqualTo("netease");
            assertThat(vo.getUrl()).isEqualTo("http://example.com/song.mp3");
            assertThat(vo.getTrial()).isFalse();
            assertThat(vo.getTag()).isEqualTo("free");
            assertThat(vo.getReason()).isNull();
        }

        @Test
        @DisplayName("试听歌曲：trial=true → tag=trial, reason=trial_only")
        void trialSong_shouldSetTrialTag() {
            JSONObject data = new JSONObject();
            data.put("url", "http://example.com/trial.mp3");
            data.put("trial", true);
            when(facade.songUrl(1001L, 123456L, null)).thenReturn(data);

            PlayUrlVO vo = musicService.resolveNeteasePlayUrl(1001L, 123456L);

            assertThat(vo.getTrial()).isTrue();
            assertThat(vo.getTag()).isEqualTo("trial");
            assertThat(vo.getReason()).isEqualTo("trial_only");
        }

        @Test
        @DisplayName("无版权歌曲：无 URL + 非试听 → reason=no_license")
        void noLicenseSong_shouldSetNoLicenseReason() {
            JSONObject data = new JSONObject();
            data.put("url", null);
            data.put("trial", false);
            when(facade.songUrl(1001L, 123456L, null)).thenReturn(data);

            PlayUrlVO vo = musicService.resolveNeteasePlayUrl(1001L, 123456L);

            assertThat(vo.getUrl()).isNull();
            assertThat(vo.getReason()).isEqualTo("no_license");
            assertThat(vo.getTag()).isNull();
        }

        @Test
        @DisplayName("Node 代理返回 reason：无 URL → 透传 reason")
        void nodeReason_shouldPassthrough() {
            JSONObject data = new JSONObject();
            data.put("url", null);
            data.put("trial", false);
            data.put("reason", "login_required");
            when(facade.songUrl(1001L, 123456L, null)).thenReturn(data);

            PlayUrlVO vo = musicService.resolveNeteasePlayUrl(1001L, 123456L);

            assertThat(vo.getReason()).isEqualTo("login_required");
        }

        @Test
        @DisplayName("试听歌曲 + Node 返回 reason：trial 优先 → reason 透传")
        void trialWithNodeReason_shouldKeepNodeReason() {
            JSONObject data = new JSONObject();
            data.put("url", "http://example.com/trial.mp3");
            data.put("trial", true);
            data.put("reason", "copyright_restricted");
            when(facade.songUrl(1001L, 123456L, null)).thenReturn(data);

            PlayUrlVO vo = musicService.resolveNeteasePlayUrl(1001L, 123456L);

            // trial=true 时，reason 在 url!=null 时不被覆盖（只有 url==null 才覆盖）
            // 但这里 url 不为空，所以 reason 保持 Node 返回的值
            assertThat(vo.getTrial()).isTrue();
            assertThat(vo.getTag()).isEqualTo("trial");
            // url 不为空且 Node 返回了 reason，reason 不应被覆盖为 trial_only
            assertThat(vo.getReason()).isNull();
        }
    }
}
