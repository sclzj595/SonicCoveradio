package com.soniccoveradio.entity.business;

import com.baomidou.mybatisplus.annotation.IdType;
import com.baomidou.mybatisplus.annotation.TableId;
import com.baomidou.mybatisplus.annotation.TableName;
import lombok.Data;

import java.time.LocalDateTime;

/**
 * 用户喜欢歌曲表实体（对应 sql/base_init.sql 中的 user_like 表）
 */
@Data
@TableName("user_like")
public class UserLikeEntity {

    @TableId(type = IdType.AUTO)
    private Long id;

    private Long userId;

    private Long musicId;

    private LocalDateTime createTime;
}
