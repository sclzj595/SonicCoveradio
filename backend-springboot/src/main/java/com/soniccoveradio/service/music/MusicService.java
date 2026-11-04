package com.soniccoveradio.service.music;

import com.baomidou.mybatisplus.extension.service.IService;
import com.soniccoveradio.dto.vo.LyricVO;
import com.soniccoveradio.dto.vo.MusicDetailVO;
import com.soniccoveradio.dto.vo.PlayUrlVO;
import com.soniccoveradio.entity.business.MusicEntity;

/**
 * 歌曲业务 Service
 */
public interface MusicService extends IService<MusicEntity> {

    /**
     * 获取播放地址
     *
     * <p>内部流程：
     * <ol>
     *   <li>从 DB 查 music 实体</li>
     *   <li>根据 music.source 走对应策略</li>
     *   <li>网易云源需要 platformUserId（从 UserContext 取），MinIO 源不需要</li>
     * </ol>
     */
    PlayUrlVO resolvePlayUrl(Long musicId, Long platformUserId);

    /**
     * 获取网易云歌曲播放地址（直连 Node 代理）
     *
     * <p>内部流程：
     * <ol>
     *   <li>调用 NeteaseApiFacade.songUrl 获取播放信息</li>
     *   <li>构造 PlayUrlVO，处理 trial / tag / reason 逻辑</li>
     * </ol>
     *
     * @param platformUserId 平台用户 ID（用于网易云 cookie 路由）
     * @param songId         网易云歌曲 ID
     */
    PlayUrlVO resolveNeteasePlayUrl(Long platformUserId, Long songId);

    /**
     * 获取歌词
     *
     * <p>优先 DB 缓存（music.lyric 字段）；无缓存则走对应源拉取并回写 DB。
     * 网易云源通过 {@code facade.lyric()} 代理获取，MinIO 自有源无歌词返回空。
     */
    LyricVO getLyric(Long musicId, Long platformUserId);

    /**
     * 获取歌曲详情（不含播放地址）
     */
    MusicDetailVO getDetail(Long musicId);

    /**
     * UPSERT 歌曲到 DB（按 source + sourceId 去重）
     *
     * @return 已存在则返回旧记录（id 不变），不存在则返回新插入的记录
     */
    MusicEntity upsertBySource(String source, String sourceId, String name, String artist,
                               String album, String cover, Integer duration, Integer fee);
}
