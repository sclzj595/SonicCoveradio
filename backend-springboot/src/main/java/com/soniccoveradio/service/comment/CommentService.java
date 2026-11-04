package com.soniccoveradio.service.comment;

import com.soniccoveradio.dto.comment.CreateCommentDTO;
import com.soniccoveradio.dto.vo.CommentVO;

import java.util.List;

public interface CommentService {
    CommentVO create(CreateCommentDTO dto, Long userId);
    void delete(Long commentId, Long userId);
    List<CommentVO> list(int targetType, Long targetId, int page, int size);
    void like(Long commentId);
    void unlike(Long commentId);
    long count(int targetType, Long targetId);
}
