package com.soniccoveradio.service.netease;

import com.baomidou.mybatisplus.extension.service.IService;
import com.soniccoveradio.entity.netease.UserNeteaseBindEntity;

/**
 * 用户网易云绑定关系 Service（DB 层）
 *
 * <p>只负责 user_netease_bind 表的 CRUD；Cookie 的存储/校验由 Node 中间层负责。
 */
public interface NeteaseBindService extends IService<UserNeteaseBindEntity> {

    /**
     * 按平台 user.id 查询当前有效绑定记录
     *
     * @param userId 平台用户 ID
     * @return 绑定记录（status=1），不存在或已解绑返回 null
     */
    UserNeteaseBindEntity findActiveByUserId(Long userId);

    /**
     * 写入或刷新绑定关系（扫码登录成功后调用）
     *
     * @param userId     平台用户 ID
     * @param neteaseUid 网易云 UID
     * @param nickname   网易云昵称
     * @param avatar     网易云头像
     * @param vipLevel   none / vip / svip
     * @return 持久化后的实体
     */
    UserNeteaseBindEntity upsertBind(Long userId, Long neteaseUid, String nickname,
                                     String avatar, String vipLevel);

    /**
     * 标记解绑（status=0，记录 unbindTime），不物理删除
     *
     * @param userId 平台用户 ID
     * @return 是否更新成功
     */
    boolean markUnbind(Long userId);

    /**
     * 更新歌单同步状态
     *
     * @param userId    平台用户 ID
     * @param status    success / failed / running
     * @param syncTime  同步时间
     */
    void updateSyncStatus(Long userId, String status, java.time.LocalDateTime syncTime);
}
