package com.soniccoveradio.entity.business;

import com.baomidou.mybatisplus.annotation.*;
import lombok.Data;

import java.time.LocalDateTime;

@Data
@TableName("search_history")
public class SearchHistoryEntity {

    @TableId(type = IdType.AUTO)
    private Long id;

    private Long userId;
    private String keyword;
    private String source;

    @TableField(fill = FieldFill.INSERT)
    private LocalDateTime createTime;
}
