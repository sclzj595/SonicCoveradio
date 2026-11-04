package com.soniccoveradio.dto.vo;

import lombok.Builder;
import lombok.Data;

@Data
@Builder
public class DeviceVO {

    private String deviceId;
    private String deviceName;
    private String platform;
    private Boolean isOnline;
    private Long lastSeenAt;
    private Boolean isCurrent;
}
