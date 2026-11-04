package com.soniccoveradio.mapper.business;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.soniccoveradio.entity.business.UserDeviceEntity;
import org.apache.ibatis.annotations.Mapper;
import org.apache.ibatis.annotations.Param;
import org.apache.ibatis.annotations.Select;
import org.apache.ibatis.annotations.Update;

import java.time.LocalDateTime;
import java.util.List;

@Mapper
public interface UserDeviceMapper extends BaseMapper<UserDeviceEntity> {

    @Select("SELECT * FROM user_device WHERE user_id = #{userId} ORDER BY is_online DESC, last_seen_at DESC")
    List<UserDeviceEntity> selectByUserId(@Param("userId") Long userId);

    @Update("UPDATE user_device SET is_online = #{isOnline}, last_seen_at = #{lastSeenAt} " +
            "WHERE user_id = #{userId} AND device_id = #{deviceId}")
    int updateOnlineStatus(@Param("userId") Long userId, @Param("deviceId") String deviceId,
                           @Param("isOnline") Integer isOnline, @Param("lastSeenAt") LocalDateTime lastSeenAt);

    @Update("<script>" +
            "INSERT INTO user_device (user_id, device_id, device_name, platform, is_online, last_seen_at) " +
            "VALUES (#{userId}, #{deviceId}, #{deviceName}, #{platform}, #{isOnline}, #{lastSeenAt}) " +
            "ON DUPLICATE KEY UPDATE device_name = #{deviceName}, platform = #{platform}, " +
            "is_online = #{isOnline}, last_seen_at = #{lastSeenAt}" +
            "</script>")
    int upsertDevice(@Param("userId") Long userId, @Param("deviceId") String deviceId,
                     @Param("deviceName") String deviceName, @Param("platform") String platform,
                     @Param("isOnline") Integer isOnline, @Param("lastSeenAt") LocalDateTime lastSeenAt);
}
