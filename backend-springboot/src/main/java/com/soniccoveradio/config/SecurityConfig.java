package com.soniccoveradio.config;

import com.alibaba.fastjson2.JSON;
import com.soniccoveradio.core.common.filter.JwtAuthFilter;
import com.soniccoveradio.core.common.filter.TraceIdFilter;
import com.soniccoveradio.core.common.result.Result;
import lombok.extern.slf4j.Slf4j;
import org.springframework.beans.factory.annotation.Value;
import org.springframework.context.annotation.Bean;
import org.springframework.context.annotation.Configuration;
import org.springframework.http.MediaType;
import org.springframework.security.config.annotation.web.builders.HttpSecurity;
import org.springframework.security.config.annotation.web.configuration.EnableWebSecurity;
import org.springframework.security.config.http.SessionCreationPolicy;
import org.springframework.security.crypto.bcrypt.BCryptPasswordEncoder;
import org.springframework.security.crypto.password.PasswordEncoder;
import org.springframework.security.web.SecurityFilterChain;
import org.springframework.security.web.authentication.UsernamePasswordAuthenticationFilter;
import org.springframework.web.cors.CorsConfiguration;
import org.springframework.web.cors.CorsConfigurationSource;
import org.springframework.web.cors.UrlBasedCorsConfigurationSource;

import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.stream.Collectors;

@Slf4j
@Configuration
@EnableWebSecurity
public class SecurityConfig {

    private static final String[] PUBLIC_PATHS = {
            "/auth/register",
            "/auth/login",
            "/auth/refresh",
            "/auth/logout",
            "/netease/qr/**",
            "/actuator/**",
            "/ws/sync/**",
            "/error",
            // 公开查询接口（无需登录即可访问）
            "/playlist/list",
            "/playlist/my",
            "/playlist/search",
            "/search/**",
            "/search",
            "/music/**",
            "/music",
            "/recommend/**",
            "/recommend",
            "/netease/**",
            "/netease",
            "/mini/music/**",
            "/device/list",
            "/device"
    };

    @Value("${vibemusic.cors.allowed-origins:}")
    private String allowedOrigins;

    @Value("${spring.profiles.active:default}")
    private String activeProfile;

    @Bean
    public PasswordEncoder passwordEncoder() {
        return new BCryptPasswordEncoder();
    }

    @Bean
    public SecurityFilterChain filterChain(HttpSecurity http, JwtAuthFilter jwtAuthFilter, TraceIdFilter traceIdFilter) throws Exception {
        http
                .csrf().disable()
                .cors().configurationSource(corsConfigurationSource())
                .and()
                .sessionManagement().sessionCreationPolicy(SessionCreationPolicy.STATELESS)
                .and()
                .authorizeRequests()
                .antMatchers(PUBLIC_PATHS).permitAll()
                .anyRequest().authenticated()
                .and()
                .exceptionHandling()
                .authenticationEntryPoint((req, resp, e) -> {
                    resp.setContentType(MediaType.APPLICATION_JSON_VALUE);
                    resp.setCharacterEncoding("UTF-8");
                    resp.setStatus(401);
                    resp.getWriter().write(JSON.toJSONString(Result.fail(401, "unauthorized: token missing or invalid")));
                })
                .accessDeniedHandler((req, resp, e) -> {
                    resp.setContentType(MediaType.APPLICATION_JSON_VALUE);
                    resp.setCharacterEncoding("UTF-8");
                    resp.setStatus(403);
                    resp.getWriter().write(JSON.toJSONString(Result.fail(403, "forbidden")));
                })
                .and()
                .addFilterBefore(traceIdFilter, UsernamePasswordAuthenticationFilter.class)
                .addFilterBefore(jwtAuthFilter, UsernamePasswordAuthenticationFilter.class);

        return http.build();
    }

    @Bean
    public CorsConfigurationSource corsConfigurationSource() {
        CorsConfiguration cfg = new CorsConfiguration();
        List<String> origins;

        if (allowedOrigins == null || allowedOrigins.trim().isEmpty()) {
            if ("default".equals(activeProfile) || "dev".equals(activeProfile)) {
                origins = Arrays.asList(
                        "http://localhost:3000",
                        "http://localhost:8080",
                        "http://127.0.0.1:3000",
                        "http://127.0.0.1:8080"
                );
            } else {
                origins = Collections.emptyList();
                log.warn("[SecurityConfig] CORS allowed-origins not configured in production profile!");
            }
        } else {
            origins = Arrays.stream(allowedOrigins.split(","))
                    .map(String::trim)
                    .filter(s -> !s.isEmpty())
                    .collect(Collectors.toList());
        }

        for (String origin : origins) {
            cfg.addAllowedOriginPattern(origin);
        }

        if ("default".equals(activeProfile) || "dev".equals(activeProfile)) {
            cfg.addAllowedOriginPattern("http://192.168.*.*:*");
            cfg.addAllowedOriginPattern("http://10.*.*.*:*");
            cfg.addAllowedOriginPattern("http://172.16.*.*:*");
            cfg.addAllowedOriginPattern("http://172.17.*.*:*");
            cfg.addAllowedOriginPattern("http://172.18.*.*:*");
            cfg.addAllowedOriginPattern("http://172.19.*.*:*");
            cfg.addAllowedOriginPattern("http://172.20.*.*:*");
            cfg.addAllowedOriginPattern("http://172.21.*.*:*");
            cfg.addAllowedOriginPattern("http://172.22.*.*:*");
            cfg.addAllowedOriginPattern("http://172.23.*.*:*");
            cfg.addAllowedOriginPattern("http://172.24.*.*:*");
            cfg.addAllowedOriginPattern("http://172.25.*.*:*");
            cfg.addAllowedOriginPattern("http://172.26.*.*:*");
            cfg.addAllowedOriginPattern("http://172.27.*.*:*");
            cfg.addAllowedOriginPattern("http://172.28.*.*:*");
            cfg.addAllowedOriginPattern("http://172.29.*.*:*");
            cfg.addAllowedOriginPattern("http://172.30.*.*:*");
            cfg.addAllowedOriginPattern("http://172.31.*.*:*");
        }

        cfg.addAllowedHeader("*");
        cfg.addAllowedMethod("*");
        cfg.setAllowCredentials(true);
        cfg.setMaxAge(3600L);
        cfg.setExposedHeaders(Collections.singletonList("Authorization"));
        UrlBasedCorsConfigurationSource src = new UrlBasedCorsConfigurationSource();
        src.registerCorsConfiguration("/**", cfg);
        log.info("[SecurityConfig] CORS allowed origins: {}", origins);
        return src;
    }
}
