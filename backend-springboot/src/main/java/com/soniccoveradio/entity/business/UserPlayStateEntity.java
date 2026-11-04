package com.soniccoveradio.entity.business;

import com.baomidou.mybatisplus.annotation.*;
import lombok.Data;

import java.time.LocalDateTime;

@Data
@TableName("user_play_state")
public class UserPlayStateEntity {

    @TableId(type = IdType.INPUT)
    private Long userId;

    private Long musicId;
    private String musicName;
    private String artist;
    private String coverUrl;
    private Long positionMs;
    private Long durationMs;
    private Integer isPlaying;
    private String playMode;
    private String deviceId;
    private String deviceName;
    private Long version;

    @TableField(fill = FieldFill.INSERT_UPDATE)
    private LocalDateTime updatedAt;
}
