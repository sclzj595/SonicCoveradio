package com.soniccoveradio.service.like;

import com.soniccoveradio.dto.vo.LikeVO;
import com.soniccoveradio.dto.vo.SearchPageVO;

public interface LikeService {
    void like(Long userId, Long musicId);
    void unlike(Long userId, Long musicId);
    boolean isLiked(Long userId, Long musicId);
    SearchPageVO list(Long userId, int page, int size);
}
