package com.soniccoveradio.core.facade;

import io.minio.*;
import io.minio.http.Method;
import lombok.RequiredArgsConstructor;
import lombok.extern.slf4j.Slf4j;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.stereotype.Component;

import javax.annotation.PostConstruct;
import java.io.InputStream;
import java.util.concurrent.TimeUnit;

/**
 * MinIO 对象存储门面（对应项目结构 core/facade/MinIoFacade.java）
 *
 * <p>封装音源文件、封面图片的上传与公网访问。
 */
@Slf4j
@Component
@RequiredArgsConstructor
public class MinIoFacade {

    private final MinioClient minioClient;

    @Value("${vibemusic.minio.bucket:vibemusic}")
    private String bucket;

    @PostConstruct
    public void init() {
        try {
            boolean exists = minioClient.bucketExists(BucketExistsArgs.builder().bucket(bucket).build());
            if (!exists) {
                minioClient.makeBucket(MakeBucketArgs.builder().bucket(bucket).build());
                log.info("[MinIO] bucket {} created", bucket);
            }
        } catch (Exception e) {
            log.warn("[MinIO] unavailable at startup ({}), will retry on first upload", e.getMessage());
        }
    }

    /**
     * 上传文件
     * @param objectName 对象名（如 audio/xxx.mp3 或 cover/xxx.jpg）
     * @param data       文件流
     * @param contentType MIME 类型
     * @param size       字节数
     * @return objectName
     */
    public String upload(String objectName, InputStream data, String contentType, long size) {
        try {
            minioClient.putObject(
                    PutObjectArgs.builder()
                            .bucket(bucket)
                            .object(objectName)
                            .stream(data, size, -1)
                            .contentType(contentType)
                            .build()
            );
            log.debug("[MinIO] uploaded {}", objectName);
            return objectName;
        } catch (Exception e) {
            log.error("[MinIO] upload failed {}: {}", objectName, e.getMessage());
            throw new RuntimeException("MinIO upload failed", e);
        }
    }

    /** 获取公网访问 URL（免签名，bucket 需设为 public） */
    public String getPublicUrl(String objectName) {
        return String.format("%s/%s/%s",
                System.getProperty("vibemusic.minio.public-base-url", "http://127.0.0.1:9000"),
                bucket, objectName);
    }

    /** 生成预签名下载 URL（7 天有效） */
    public String getPresignedUrl(String objectName) {
        try {
            return minioClient.getPresignedObjectUrl(
                    GetPresignedObjectUrlArgs.builder()
                            .method(Method.GET)
                            .bucket(bucket)
                            .object(objectName)
                            .expiry(7, TimeUnit.DAYS)
                            .build()
            );
        } catch (Exception e) {
            log.error("[MinIO] presigned url failed {}: {}", objectName, e.getMessage());
            throw new RuntimeException("MinIO presigned url failed", e);
        }
    }
}
