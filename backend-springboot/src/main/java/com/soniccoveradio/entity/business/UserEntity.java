package com.soniccoveradio.entity.business;

import com.baomidou.mybatisplus.annotation.IdType;
import com.baomidou.mybatisplus.annotation.TableId;
import com.baomidou.mybatisplus.annotation.TableName;
import lombok.Data;

import java.time.LocalDateTime;

/**
 * 用户表实体（对应 sql/base_init.sql 中的 user 表）
 *
 * <p>{@code password} 字段存储 BCrypt 哈希，禁止明文落库；对外返回时务必走
 * {@link com.soniccoveradio.dto.vo.UserProfileVO}，切勿直接序列化本实体避免密码泄漏。
 */
@Data
@TableName("user")
public class UserEntity {

    @TableId(type = IdType.AUTO)
    private Long id;

    private String username;

    /** BCrypt 哈希，不对外暴露 */
    private String password;

    private String nickname;

    private String avatar;

    private String email;

    private String phone;

    /** 1 正常 / 0 禁用 */
    private Integer status;

    private LocalDateTime createTime;

    private LocalDateTime updateTime;
}
