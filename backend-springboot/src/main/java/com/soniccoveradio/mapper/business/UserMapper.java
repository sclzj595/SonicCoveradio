package com.soniccoveradio.mapper.business;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.soniccoveradio.entity.business.UserEntity;
import org.apache.ibatis.annotations.Mapper;

/**
 * 用户 Mapper（MyBatis-Plus BaseMapper 提供基础 CRUD）
 */
@Mapper
public interface UserMapper extends BaseMapper<UserEntity> {
}
