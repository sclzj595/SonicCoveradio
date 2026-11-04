package com.soniccoveradio.dto.vo;

import lombok.Data;

import java.util.List;

/**
 * 搜索分页结果 VO
 */
@Data
public class SearchPageVO {

    private Long total;
    private Integer page;
    private Integer size;
    /** 泛型列表：SearchResultVO / HistoryVO / LikeVO 均可 */
    private List<?> list;
}
