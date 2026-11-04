package com.soniccoveradio.dto.vo;

import lombok.Data;

/**
 * 登录成功返回 VO（不含敏感信息）
 */
@Data
public class LoginVO {

    private String accessToken;
    private String refreshToken;
    private Long userId;
    private String username;
    private String nickname;
    private String avatar;
}
