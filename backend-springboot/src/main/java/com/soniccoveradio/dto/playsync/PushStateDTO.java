package com.soniccoveradio.dto.playsync;

import lombok.Data;

import javax.validation.constraints.NotBlank;
import javax.validation.constraints.NotNull;
import javax.validation.constraints.Pattern;

@Data
public class PushStateDTO {

    @NotNull(message = "musicId不能为空")
    private Object musicId;

    public Long getMusicIdAsLong() {
        if (musicId == null) {
            return null;
        }
        if (musicId instanceof Long) {
            return (Long) musicId;
        }
        if (musicId instanceof String) {
            return Long.parseLong((String) musicId);
        }
        if (musicId instanceof Number) {
            return ((Number) musicId).longValue();
        }
        throw new IllegalArgumentException("musicId must be a number");
    }

    @NotNull(message = "positionMs不能为空")
    private Long positionMs;

    private Long durationMs;

    private Boolean isPlaying;

    @Pattern(regexp = "order|loop|random", message = "playMode只能是order/loop/random")
    private String playMode;

    @NotBlank(message = "deviceId不能为空")
    private String deviceId;

    private String deviceName;

    private String platform;

    private String musicName;

    private String artist;

    private String coverUrl;

    @NotNull(message = "clientTimestamp不能为空")
    private Long clientTimestamp;
}
