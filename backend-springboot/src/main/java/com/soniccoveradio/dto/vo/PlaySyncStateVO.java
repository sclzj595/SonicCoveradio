package com.soniccoveradio.dto.vo;

import lombok.Builder;
import lombok.Data;

@Data
@Builder
public class PlaySyncStateVO {

    private Long musicId;
    private String name;
    private String artist;
    private String coverUrl;
    private Long positionMs;
    private Long durationMs;
    private Boolean isPlaying;
    private String playMode;
    private String activeDeviceId;
    private String activeDeviceName;
    private Long version;
    private Long updatedAt;
}
