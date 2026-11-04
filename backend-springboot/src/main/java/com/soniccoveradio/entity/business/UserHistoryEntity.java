package com.soniccoveradio.entity.business;

import com.baomidou.mybatisplus.annotation.IdType;
import com.baomidou.mybatisplus.annotation.TableId;
import com.baomidou.mybatisplus.annotation.TableName;
import lombok.Data;

import java.time.LocalDateTime;

/**
 * 播放历史表实体（对应 sql/base_init.sql 中的 user_history 表）
 */
@Data
@TableName("user_history")
public class UserHistoryEntity {

    @TableId(type = IdType.AUTO)
    private Long id;

    private Long userId;

    private Long musicId;

    private LocalDateTime playTime;

    private Integer playCount;
}
