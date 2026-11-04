package com.soniccoveradio;

import org.mybatis.spring.annotation.MapperScan;
import org.springframework.boot.SpringApplication;
import org.springframework.boot.autoconfigure.SpringBootApplication;
import org.springframework.context.annotation.ComponentScan;
import org.springframework.scheduling.annotation.EnableAsync;

/**
 * SonicCoveradio 主启动类
 */
@SpringBootApplication
@ComponentScan(basePackages = {"com.soniccoveradio"})
@MapperScan(basePackages = {"com.soniccoveradio.mapper"})
@EnableAsync
public class SonicCoveradioApplication {

    public static void main(String[] args) {
        SpringApplication.run(SonicCoveradioApplication.class, args);
    }
}
