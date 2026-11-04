package com.soniccoveradio.dto.vo;

import lombok.Data;
import java.util.List;

@Data
public class PlaylistDetailVO {
    private Long id;
    private String name;
    private String cover;
    private String description;
    private Long creatorId;
    private Boolean isOfficial;
    private String source;
    private Integer trackCount;
    private String createTime;
    private List<SearchResultVO> tracks;
}
