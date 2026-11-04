package com.soniccoveradio.dto.vo;

import lombok.Data;
import java.util.List;

/**
 * 首页推荐 Feed VO
 *   Section[] 模式：每个 Section 有 type + title + 具体数据
 *   以后新增 AI推荐/猜你喜欢/继续播放 只需加 Section，不动接口结构
 */
@Data
public class HomeFeedVO {

    private Boolean loggedIn;
    private List<HomeSection> sections;

    // ——— Section ———
    @Data
    public static class HomeSection {
        private String type;       // "dailySongs" / "recommendPlaylists" / "rankings" / "newSongs" / ...
        private String title;
        private String subtitle;

        // 按照 type 取用对应的字段
        private List<SearchResultVO> songs;
        private List<PlaylistVO> playlists;
        private List<RankingItem> rankings;
        private List<BannerItem> banners;
    }

    // ——— 排行榜条目 ———
    @Data
    public static class RankingItem {
        private Long id;
        private String name;
        private String cover;
        private Integer trackCount;
        private Long playCount;
        private String updateFrequency;
    }

    // ——— Banner ———
    @Data
    public static class BannerItem {
        private Long targetId;
        private String targetType; // "playlist" / "song" / "album"
        private String imageUrl;
        private String title;
    }
}
