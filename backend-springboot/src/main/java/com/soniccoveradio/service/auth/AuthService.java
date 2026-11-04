package com.soniccoveradio.service.auth;

import com.soniccoveradio.dto.auth.LoginDTO;
import com.soniccoveradio.dto.auth.RegisterDTO;
import com.soniccoveradio.dto.vo.LoginVO;
import com.soniccoveradio.dto.vo.UserProfileVO;

/**
 * 鉴权业务服务（登录 / 注册 / 当前用户信息）
 *
 * <p>组合 {@link com.soniccoveradio.service.user.UserService}（用户 CRUD）、
 * {@link com.soniccoveradio.core.common.jwt.JwtUtil}（Token）、PasswordEncoder（BCrypt 校验），
 * 对 Controller 层提供鉴权闭环。Controller 不直接碰这些底层组件。
 */
public interface AuthService {

    /** 注册并自动登录，返回 token + 用户信息 */
    LoginVO register(RegisterDTO dto);

    /** 登录校验 + 颁发 token */
    LoginVO login(LoginDTO dto);

    /** 刷新 access token */
    String refresh(String refreshToken);

    /** 登出：将 refresh token 加入 Redis 黑名单，吊销后续刷新 */
    void logout(String refreshToken);

    /** 获取当前登录用户信息 */
    UserProfileVO getProfile(Long userId);
}
