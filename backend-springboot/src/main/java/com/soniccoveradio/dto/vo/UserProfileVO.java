package com.soniccoveradio.dto.vo;

import lombok.Data;

/**
 * 用户信息 VO（对外展示，不含密码）
 */
@Data
public class UserProfileVO {

    private Long id;
    private String username;
    private String nickname;
    private String avatar;
    private String email;
    private String phone;
    private Integer status;
}
