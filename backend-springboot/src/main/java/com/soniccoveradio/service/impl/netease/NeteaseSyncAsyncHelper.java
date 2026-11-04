package com.soniccoveradio.service.impl.netease;

import lombok.extern.slf4j.Slf4j;
import org.springframework.context.annotation.Lazy;
import org.springframework.scheduling.annotation.Async;
import org.springframework.stereotype.Component;

/**
 * 网易云歌单同步异步调度 Helper
 *
 * <p>核心作用：解决 Spring @Async 自调用代理失效问题。
 *
 * <p>原理：Spring AOP 基于代理，当 {@code NeteaseSyncServiceImpl.triggerSyncUserPlaylists()}
 * 内部直接调用 {@code this.doSyncUserPlaylists()} 时，@Async 注解不会被代理拦截，
 * 方法会在当前线程同步执行，导致：
 * <ul>
 *   <li>接口阻塞直到同步完成</li>
 *   <li>ClientAbortException（前端超时断开，后端还在写响应）</li>
 * </ul>
 *
 * <p>解决方案：将 {@code @Async} 方法移至独立 Bean（本类），通过 Spring 依赖注入调用，
 * 确保 AOP 代理生效，方法真正在 {@code neteaseSyncExecutor} 线程池中异步执行。
 *
 * <p>线程池配置：{@link com.soniccoveradio.config.AsyncConfig#neteaseSyncExecutor}
 */
@Slf4j
@Component
public class NeteaseSyncAsyncHelper {

    private final NeteaseSyncServiceImpl neteaseSyncService;

    // 显式构造函数：@Lazy 打破与 NeteaseSyncServiceImpl 的循环依赖
    public NeteaseSyncAsyncHelper(@Lazy NeteaseSyncServiceImpl neteaseSyncService) {
        this.neteaseSyncService = neteaseSyncService;
    }

    /**
     * 异步执行歌单同步（由 Spring AOP 代理调度到 neteaseSyncExecutor 线程池）
     *
     * @param platformUserId 平台用户 ID
     * @param recordId       导入记录 ID
     */
    @Async("neteaseSyncExecutor")
    public void asyncDoSyncUserPlaylists(Long platformUserId, Long recordId) {
        log.info("[AsyncHelper] dispatching sync task userId={} recordId={} thread={}",
                platformUserId, recordId, Thread.currentThread().getName());
        neteaseSyncService.doSyncUserPlaylists(platformUserId, recordId);
    }
}
