package com.soniccoveradio.dto.comment;

import lombok.Data;

import javax.validation.constraints.Max;
import javax.validation.constraints.Min;
import javax.validation.constraints.NotBlank;
import javax.validation.constraints.NotNull;
import javax.validation.constraints.Size;

@Data
public class CreateCommentDTO {
    @NotNull(message = "targetType不能为空")
    @Min(value = 1, message = "targetType只能是1或2")
    @Max(value = 2, message = "targetType只能是1或2")
    private Integer targetType; // 1歌曲 2歌单
    @NotNull(message = "targetId不能为空")
    @Min(value = 1, message = "targetId不合法")
    private Long targetId;
    /** 父评论ID（回复时传） */
    private Long parentId;
    @NotBlank(message = "content不能为空")
    @Size(min = 1, max = 1024, message = "content长度1-1024")
    private String content;
}
