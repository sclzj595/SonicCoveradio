package com.soniccoveradio.dto.vo;

import com.fasterxml.jackson.annotation.JsonInclude;
import lombok.Data;

/**
 * 歌词 VO
 *
 * <p>对应网易云歌词返回结构，多语言歌词按需返回。
 */
@Data
@JsonInclude(JsonInclude.Include.NON_NULL)
public class LyricVO {

    private Long musicId;

    /** 原文歌词（LRC 格式字符串） */
    private String lrc;

    /** 翻译歌词 */
    private String tlyric;

    /** 罗马音歌词 */
    private String romalrc;

    /** 无歌词时前端提示文案 */
    private String msg;

    public static LyricVO empty(Long musicId) {
        LyricVO v = new LyricVO();
        v.musicId = musicId;
        v.msg = "暂无歌词";
        return v;
    }

    public static LyricVO of(Long musicId, String lrc, String tlyric, String romalrc) {
        LyricVO v = new LyricVO();
        v.musicId = musicId;
        v.lrc = lrc;
        v.tlyric = tlyric;
        v.romalrc = romalrc;
        return v;
    }
}
