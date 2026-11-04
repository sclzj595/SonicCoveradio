package com.soniccoveradio.dto.vo;

import lombok.Data;

/**
 * 搜索结果单条 VO
 */
@Data
public class SearchResultVO {

    private Long musicId;
    private String name;
    private String artist;
    private Long artistId;
    private String album;
    private String cover;
    private Integer duration;
    private String source;
    private String sourceId;
    private Integer fee;
}
