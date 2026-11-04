package com.soniccoveradio.config;

import io.minio.MinioClient;
import lombok.extern.slf4j.Slf4j;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.context.annotation.Bean;
import org.springframework.context.annotation.Configuration;

/**
 * MinIO 客户端配置
 */
@Slf4j
@Configuration
public class MinioConfig {

    @Value("${vibemusic.minio.endpoint:http://127.0.0.1:9000}")
    private String endpoint;

    @Value("${vibemusic.minio.access-key:vibemusic}")
    private String accessKey;

    @Value("${vibemusic.minio.secret-key:vibemusic123}")
    private String secretKey;

    @Bean
    public MinioClient minioClient() {
        log.info("[MinioConfig] creating MinioClient endpoint={}", endpoint);
        return MinioClient.builder()
                .endpoint(endpoint)
                .credentials(accessKey, secretKey)
                .build();
    }
}
