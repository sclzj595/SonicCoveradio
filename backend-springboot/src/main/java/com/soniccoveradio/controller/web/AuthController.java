package com.soniccoveradio.controller.web;

import com.soniccoveradio.core.common.context.UserContext;
import com.soniccoveradio.core.common.result.Result;
import com.soniccoveradio.dto.auth.LoginDTO;
import com.soniccoveradio.dto.auth.RegisterDTO;
import com.soniccoveradio.dto.vo.LoginVO;
import com.soniccoveradio.dto.vo.UserProfileVO;
import com.soniccoveradio.service.auth.AuthService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestHeader;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

import javax.validation.Valid;
import java.util.HashMap;
import java.util.Map;

/**
 * 鉴权 Controller
 *
 * <p>路径前缀：{@code /auth}（结合 context-path=/api，最终为 {@code /api/auth/*}）
 *
 * <p>控制层轻量化：仅转发 + 参数校验，业务逻辑全部在 {@link AuthService}。
 *
 * <table>
 *   <tr><th>方法</th><th>路径</th><th>鉴权</th><th>说明</th></tr>
 *   <tr><td>POST</td><td>/auth/register</td><td>放行</td><td>注册并返回 token</td></tr>
 *   <tr><td>POST</td><td>/auth/login</td><td>放行</td><td>登录返回 token</td></tr>
 *   <tr><td>POST</td><td>/auth/refresh</td><td>放行</td><td>刷新 access token</td></tr>
 *   <tr><td>POST</td><td>/auth/logout</td><td>放行</td><td>登出并吊销 refresh token</td></tr>
 *   <tr><td>GET</td><td>/auth/profile</td><td>需 JWT</td><td>获取当前登录用户信息</td></tr>
 * </table>
 */
@Slf4j
@RestController
@RequestMapping("/auth")
@RequiredArgsConstructor
public class AuthController {

    private final AuthService authService;

    @PostMapping("/register")
    public Result<LoginVO> register(@Valid @RequestBody RegisterDTO dto) {
        return Result.ok(authService.register(dto));
    }

    @PostMapping("/login")
    public Result<LoginVO> login(@Valid @RequestBody LoginDTO dto) {
        return Result.ok(authService.login(dto));
    }

    @PostMapping("/refresh")
    public Result<Map<String, Object>> refresh(@RequestBody Map<String, String> body) {
        String refreshToken = body.get("refreshToken");
        if (refreshToken == null || refreshToken.isEmpty()) {
            return Result.fail(400, "missing refreshToken");
        }
        String newAccess = authService.refresh(refreshToken);
        Map<String, Object> data = new HashMap<>(2);
        data.put("accessToken", newAccess);
        return Result.ok(data);
    }

    @PostMapping("/logout")
    public Result<Map<String, Object>> logout(@RequestBody Map<String, String> body) {
        String refreshToken = body.get("refreshToken");
        if (refreshToken == null || refreshToken.isEmpty()) {
            return Result.fail(400, "missing refreshToken");
        }
        authService.logout(refreshToken);
        Map<String, Object> data = new HashMap<>(2);
        data.put("loggedOut", true);
        return Result.ok(data);
    }

    @GetMapping("/profile")
    public Result<UserProfileVO> profile(
            @RequestHeader(value = "X-Platform-User-Id", required = false) Long headerUid) {
        Long uid = UserContext.getUserIdOr(headerUid);
        if (uid == null) {
            throw new IllegalArgumentException("missing user identity: provide JWT or X-Platform-User-Id header");
        }
        return Result.ok(authService.getProfile(uid));
    }
}
