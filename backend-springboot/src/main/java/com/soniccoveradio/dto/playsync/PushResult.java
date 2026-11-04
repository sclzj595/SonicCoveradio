package com.soniccoveradio.dto.playsync;

import lombok.Builder;
import lombok.Data;

@Data
@Builder
public class PushResult {

    private Boolean accepted;
    private Long version;
    private String rejectReason;

    public static PushResult accepted(Long version) {
        return PushResult.builder().accepted(true).version(version).build();
    }

    public static PushResult rejected(String reason) {
        return PushResult.builder().accepted(false).rejectReason(reason).build();
    }
}
