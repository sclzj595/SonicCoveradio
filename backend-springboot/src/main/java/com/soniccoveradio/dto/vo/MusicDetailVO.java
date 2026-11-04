package com.soniccoveradio.dto.vo;

import lombok.Data;

/**
 * 歌曲详情 VO
 */
@Data
public class MusicDetailVO {

    private Long musicId;
    private String name;
    private String artist;
    /** 歌手 ID（网易云源时为网易云歌手 ID） */
    private Long artistId;
    private String album;
    private String cover;
    private Integer duration;
    private String source;
    private String sourceId;
    private Integer fee;
    /** LRC 原文字符串，无则 null */
    private String lyric;
}
