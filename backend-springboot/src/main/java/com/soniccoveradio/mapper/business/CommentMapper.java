package com.soniccoveradio.mapper.business;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.soniccoveradio.entity.business.CommentEntity;
import org.apache.ibatis.annotations.Mapper;
import org.apache.ibatis.annotations.Update;

/**
 * 评论 Mapper
 *
 * <p>点赞走原子 SQL：{@code UPDATE comment SET like_count = like_count + 1 WHERE id = ? AND like_count >= 0}
 */
@Mapper
public interface CommentMapper extends BaseMapper<CommentEntity> {

    @Update("UPDATE comment SET like_count = like_count + 1 WHERE id = #{id} AND like_count >= 0 AND is_deleted = 0")
    int incrementLike(Long id);

    @Update("UPDATE comment SET like_count = like_count - 1 WHERE id = #{id} AND like_count > 0 AND is_deleted = 0")
    int decrementLike(Long id);
}
