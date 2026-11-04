package com.soniccoveradio.mapper.business;

import com.baomidou.mybatisplus.core.mapper.BaseMapper;
import com.soniccoveradio.entity.business.UserPlayStateEntity;
import org.apache.ibatis.annotations.Mapper;
import org.apache.ibatis.annotations.Param;
import org.apache.ibatis.annotations.Update;

@Mapper
public interface UserPlayStateMapper extends BaseMapper<UserPlayStateEntity> {

    @Update("UPDATE user_play_state SET music_id = #{entity.musicId}, " +
            "music_name = #{entity.musicName}, artist = #{entity.artist}, " +
            "cover_url = #{entity.coverUrl}, position_ms = #{entity.positionMs}, " +
            "duration_ms = #{entity.durationMs}, is_playing = #{entity.isPlaying}, " +
            "play_mode = #{entity.playMode}, device_id = #{entity.deviceId}, " +
            "device_name = #{entity.deviceName}, version = version + 1, " +
            "updated_at = NOW() WHERE user_id = #{entity.userId} AND version = #{expectedVersion}")
    int updateByIdWithVersion(@Param("entity") UserPlayStateEntity entity, @Param("expectedVersion") Long expectedVersion);
}
