package com.soniccoveradio.service.impl.netease;

import com.baomidou.mybatisplus.core.conditions.query.LambdaQueryWrapper;
import com.baomidou.mybatisplus.extension.service.impl.ServiceImpl;
import com.soniccoveradio.entity.netease.UserNeteaseBindEntity;
import com.soniccoveradio.mapper.netease.UserNeteaseBindMapper;
import com.soniccoveradio.service.netease.NeteaseBindService;
import lombok.extern.slf4j.Slf4j;
import org.springframework.stereotype.Service;
import org.springframework.transaction.annotation.Transactional;

import java.time.LocalDateTime;

/**
 * {@link NeteaseBindService} 默认实现
 */
@Slf4j
@Service
public class NeteaseBindServiceImpl
        extends ServiceImpl<UserNeteaseBindMapper, UserNeteaseBindEntity>
        implements NeteaseBindService {

    private static final String COOKIE_KEY_PREFIX = "soniccoveradio:netease:cookie:";

    @Override
    public UserNeteaseBindEntity findActiveByUserId(Long userId) {
        if (userId == null) {
            return null;
        }
        LambdaQueryWrapper<UserNeteaseBindEntity> w = new LambdaQueryWrapper<>();
        w.eq(UserNeteaseBindEntity::getUserId, userId)
                .eq(UserNeteaseBindEntity::getStatus, 1)
                .last("LIMIT 1");
        return getOne(w);
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public UserNeteaseBindEntity upsertBind(Long userId, Long neteaseUid, String nickname,
                                            String avatar, String vipLevel) {
        // 先把同 user_id 的旧记录全部置为已解绑（防止 status=1 唯一性冲突）
        UserNeteaseBindEntity existing = findActiveByUserId(userId);
        if (existing != null) {
            if (existing.getNeteaseUid() != null && existing.getNeteaseUid().equals(neteaseUid)) {
                // 同一网易云账号：直接更新展示字段
                existing.setNeteaseNickname(nickname);
                existing.setNeteaseAvatar(avatar);
                existing.setVipLevel(vipLevel);
                existing.setBindTime(LocalDateTime.now());
                existing.setStatus(1);
                existing.setUnbindTime(null);
                updateById(existing);
                return existing;
            }
            // 不同网易云账号：把旧的标记为解绑
            existing.setStatus(0);
            existing.setUnbindTime(LocalDateTime.now());
            updateById(existing);
        }

        // 再创建新绑定记录
        UserNeteaseBindEntity entity = new UserNeteaseBindEntity();
        entity.setUserId(userId);
        entity.setNeteaseUid(neteaseUid);
        entity.setNeteaseNickname(nickname);
        entity.setNeteaseAvatar(avatar);
        entity.setVipLevel(vipLevel == null ? "none" : vipLevel);
        entity.setCookieCacheKey(COOKIE_KEY_PREFIX + userId);
        entity.setBindTime(LocalDateTime.now());
        entity.setStatus(1);
        save(entity);
        log.info("[NeteaseBind] upsert success userId={} neteaseUid={}", userId, neteaseUid);
        return entity;
    }

    @Override
    @Transactional(rollbackFor = Exception.class)
    public boolean markUnbind(Long userId) {
        UserNeteaseBindEntity existing = findActiveByUserId(userId);
        if (existing == null) {
            return false;
        }
        existing.setStatus(0);
        existing.setUnbindTime(LocalDateTime.now());
        boolean ok = updateById(existing);
        if (ok) {
            log.info("[NeteaseBind] markUnbind success userId={}", userId);
        }
        return ok;
    }

    @Override
    public void updateSyncStatus(Long userId, String status, LocalDateTime syncTime) {
        UserNeteaseBindEntity existing = findActiveByUserId(userId);
        if (existing == null) {
            log.warn("[NeteaseBind] updateSyncStatus but not bound, userId={}", userId);
            return;
        }
        existing.setLastSyncStatus(status);
        if (syncTime != null) {
            existing.setLastSyncTime(syncTime);
        }
        updateById(existing);
    }
}
