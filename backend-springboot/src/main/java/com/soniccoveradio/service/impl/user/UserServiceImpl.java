package com.soniccoveradio.service.impl.user;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.baomidou.mybatisplus.extension.service.impl.ServiceImpl;
import com.soniccoveradio.core.common.exception.BizException;
import com.soniccoveradio.entity.business.UserEntity;
import com.soniccoveradio.mapper.business.UserMapper;
import com.soniccoveradio.service.user.UserService;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.security.crypto.password.PasswordEncoder;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

/**
 * {@link UserService} 默认实现
 *
 * <p>密码 BCrypt 哈希在本层完成；用户名唯一性先查后插 + user 表 uk_username 唯一索引兜底。
 */
@Slf4j
@Service
@RequiredArgsConstructor
public class UserServiceImpl extends ServiceImpl<UserMapper, UserEntity> implements UserService {

    private final PasswordEncoder passwordEncoder;

    @Override
    @Transactional(rollbackFor = Exception.class)
    public UserEntity register(String username, String rawPassword, String nickname, String email, String phone) {
        if (findByUsername(username) != null) {
            throw BizException.of(1001, "用户名已存在");
        }
        UserEntity u = new UserEntity();
        u.setUsername(username);
        u.setPassword(passwordEncoder.encode(rawPassword));
        u.setNickname(nickname != null && !nickname.isEmpty() ? nickname : username);
        u.setEmail(email);
        u.setPhone(phone);
        u.setStatus(1);
        save(u);
        log.info("[UserService] register ok id={} username={}", u.getId(), u.getUsername());
        return u;
    }

    @Override
    public UserEntity findByUsername(String username) {
        if (username == null || username.isEmpty()) {
            return null;
        }
        LambdaQueryWrapper<UserEntity> w = new LambdaQueryWrapper<>();
        w.eq(UserEntity::getUsername, username).last("LIMIT 1");
        return getOne(w);
    }

    @Override
    public UserEntity findById(Long id) {
        if (id == null) {
            return null;
        }
        return getById(id);
    }
}
