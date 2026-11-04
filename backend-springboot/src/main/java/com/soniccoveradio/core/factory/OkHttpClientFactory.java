package com.soniccoveradio.core.factory;

import com.soniccoveradio.config.NeteaseProxyConfig;
import okhttp3.OkHttpClient;
import org.springframework.context.annotation.Bean;
import org.springframework.context.annotation.Configuration;

import java.util.concurrent.TimeUnit;

/**
 * OkHttp3 客户端配置（对应项目结构 core/factory/OkHttpClientFactory.java）
 *
 * <p>专门用于调用 Node 网易云代理中间层
 */
@Configuration
public class OkHttpClientFactory {

    @Bean(name = "neteaseProxyHttpClient")
    public OkHttpClient neteaseProxyHttpClient(NeteaseProxyConfig config) {
        return new OkHttpClient.Builder()
                .connectTimeout(config.getConnectTimeoutMs(), TimeUnit.MILLISECONDS)
                .readTimeout(config.getReadTimeoutMs(), TimeUnit.MILLISECONDS)
                .writeTimeout(config.getReadTimeoutMs(), TimeUnit.MILLISECONDS)
                .retryOnConnectionFailure(true)
                .build();
    }
}
