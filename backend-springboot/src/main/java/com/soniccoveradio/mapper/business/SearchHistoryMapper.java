package com.soniccoveradio.mapper.business;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.soniccoveradio.entity.business.SearchHistoryEntity;
import org.apache.ibatis.annotations.Delete;
import org.apache.ibatis.annotations.Mapper;
import org.apache.ibatis.annotations.Param;
import org.apache.ibatis.annotations.Select;

import java.util.List;

@Mapper
public interface SearchHistoryMapper extends BaseMapper<SearchHistoryEntity> {

    @Select("SELECT * FROM search_history WHERE user_id = #{userId} ORDER BY create_time DESC LIMIT #{limit}")
    List<SearchHistoryEntity> selectByUserId(@Param("userId") Long userId, @Param("limit") int limit);

    @Delete("DELETE FROM search_history WHERE user_id = #{userId}")
    int deleteByUserId(@Param("userId") Long userId);

    @Delete("DELETE FROM search_history WHERE user_id = #{userId} AND keyword = #{keyword} LIMIT 1")
    int deleteByUserAndKeyword(@Param("userId") Long userId, @Param("keyword") String keyword);
}
