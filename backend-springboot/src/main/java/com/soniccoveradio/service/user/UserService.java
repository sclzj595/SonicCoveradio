package com.soniccoveradio.service.user;

import com.baomidou.mybatisplus.extension.service.IService;
import com.soniccoveradio.core.common.exception.BizException;
import com.soniccoveradio.entity.business.UserEntity;

/**
 * 用户领域服务（纯用户 CRUD，不含鉴权 / Token 逻辑）
 *
 * <p>鉴权逻辑见 {@link com.soniccoveradio.service.auth.AuthService}，职责分离避免 god object。
 */
public interface UserService extends IService<UserEntity> {

    /**
     * 注册：创建用户（密码 BCrypt 哈希由实现层处理）
     *
     * @return 新建用户实体（含 id）
     * @throws BizException 用户名已存在（code=1001）
     */
    UserEntity register(String username, String rawPassword, String nickname, String email, String phone);

    /**
     * 按用户名查（含密码哈希，仅内部使用，勿直接返回前端）
     */
    UserEntity findByUsername(String username);

    /**
     * 按 id 查
     */
    UserEntity findById(Long id);
}
