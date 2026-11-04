package com.soniccoveradio.config;

import org.springframework.context.annotation.Bean;
import org.springframework.context.annotation.Configuration;
import org.springframework.scheduling.concurrent.ThreadPoolTaskExecutor;

import java.util.concurrent.ThreadPoolExecutor;

/**
 * 网易云歌单同步独立线程池配置（对应需求补充 2.1.3）
 *
 * <p>批量同步歌单任务异步执行，不占用 SpringBoot 核心播放、检索线程
 */
@Configuration
public class AsyncConfig {

    @Bean(name = "neteaseSyncExecutor")
    public ThreadPoolTaskExecutor neteaseSyncExecutor(NeteaseProxyConfig config) {
        ThreadPoolTaskExecutor executor = new ThreadPoolTaskExecutor();
        executor.setCorePoolSize(config.getSyncPoolCore());
        executor.setMaxPoolSize(config.getSyncPoolMax());
        executor.setQueueCapacity(config.getSyncPoolQueue());
        executor.setThreadNamePrefix("netease-sync-");
        executor.setRejectedExecutionHandler(new ThreadPoolExecutor.CallerRunsPolicy());
        executor.setWaitForTasksToCompleteOnShutdown(true);
        executor.setAwaitTerminationSeconds(30);
        executor.initialize();
        return executor;
    }
}
