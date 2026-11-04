package com.soniccoveradio.dto.vo;

import lombok.Data;
import java.util.List;

@Data
public class CommentVO {
    private Long id;
    private Integer targetType;
    private Long targetId;
    private Long userId;
    private String nickname;
    private String avatar;
    private Long parentId;
    private String content;
    private Integer likeCount;
    private List<CommentVO> replies;
    private Long replyCount;
    private String createTime;
}
