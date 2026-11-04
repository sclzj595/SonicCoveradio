package com.soniccoveradio.entity.business;

import com.baomidou.mybatisplus.annotation.IdType;
import com.baomidou.mybatisplus.annotation.TableId;
import com.baomidou.mybatisplus.annotation.TableLogic;
import com.baomidou.mybatisplus.annotation.TableName;
import lombok.Data;

import java.time.LocalDateTime;

/**
 * 评论表实体（对应 sql/base_init.sql 中的 comment 表）
 *
 * <p>{@code isDeleted} 启用 MyBatis-Plus 逻辑删除（值与全局 db-config 对齐：1=已删）
 */
@Data
@TableName("comment")
public class CommentEntity {

    @TableId(type = IdType.AUTO)
    private Long id;

    /** 1 歌曲 / 2 歌单 */
    private Integer targetType;

    private Long targetId;

    private Long userId;

    /** 父评论 ID（楼中楼回复） */
    private Long parentId;

    private String content;

    /** 点赞数（读写需原子，走 MySQL UPDATE SET like_count=like_count+1 WHERE id=? and like_count>=0） */
    private Integer likeCount;

    @TableLogic
    private Integer isDeleted;

    private LocalDateTime createTime;

    private LocalDateTime updateTime;
}
