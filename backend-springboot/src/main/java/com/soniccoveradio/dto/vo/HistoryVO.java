package com.soniccoveradio.dto.vo;

import lombok.Data;

@Data
public class HistoryVO {
    private Long musicId;
    private String name;
    private String artist;
    private String album;
    private String cover;
    private Integer duration;
    private String source;
    private String sourceId;
    private Integer fee;
    private String playTime;
    private Integer playCount;
}
