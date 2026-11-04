package com.soniccoveradio.mapper.business;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.soniccoveradio.entity.business.MusicEntity;
import org.apache.ibatis.annotations.Mapper;

/**
 * 歌曲 Mapper（MyBatis-Plus BaseMapper 已提供基础 CRUD）
 */
@Mapper
public interface MusicMapper extends BaseMapper<MusicEntity> {
}
