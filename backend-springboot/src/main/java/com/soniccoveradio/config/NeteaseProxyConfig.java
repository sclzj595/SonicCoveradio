package com.soniccoveradio.config;

import lombok.Data;
import org.springframework.boot.context.properties.ConfigurationProperties;
import org.springframework.context.annotation.Configuration;

/**
 * Node 网易云代理中间层配置（对应需求补充 2.1）
 *
 * <p>对应 application.yml 中 vibemusic.netease-proxy 节点
 */
@Data
@Configuration
@ConfigurationProperties(prefix = "vibemusic.netease-proxy")
public class NeteaseProxyConfig {

    /** Node 中间层地址，如 http://127.0.0.1:7000 */
    private String baseUrl;

    /** 内部调用 token，对应 Node 服务的 PROXY_INTERNAL_TOKEN */
    private String internalToken;

    /** 连接超时（毫秒） */
    private int connectTimeoutMs = 3000;

    /** 读取超时（毫秒） */
    private int readTimeoutMs = 8000;

    /** 歌单同步线程池核心线程数 */
    private int syncPoolCore = 2;

    /** 歌单同步线程池最大线程数 */
    private int syncPoolMax = 4;

    /** 歌单同步线程池队列容量 */
    private int syncPoolQueue = 100;
}
