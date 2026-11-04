package com.soniccoveradio.core.common.filter;

import org.slf4j.MDC;
import org.springframework.stereotype.Component;
import org.springframework.web.filter.OncePerRequestFilter;

import javax.servlet.FilterChain;
import javax.servlet.ServletException;
import javax.servlet.http.HttpServletRequest;
import javax.servlet.http.HttpServletResponse;
import java.io.IOException;
import java.util.UUID;

/**
 * 请求链路追踪过滤器
 *
 * <p>每个请求生成一个 traceId（UUID 前 8 位），放入 SLF4J MDC，
 * 日志格式中可用 %X{traceId} 输出；同时通过 X-Trace-Id 响应头返回给前端。
 *
 * <p>请求结束时清理 MDC，避免 Tomcat 线程池复用导致的串日志。
 */
@Component
public class TraceIdFilter extends OncePerRequestFilter {

    public static final String TRACE_ID_KEY = "traceId";
    public static final String TRACE_ID_HEADER = "X-Trace-Id";

    @Override
    protected void doFilterInternal(HttpServletRequest req, HttpServletResponse resp, FilterChain chain)
            throws ServletException, IOException {
        // UUID 前 8 位（标准 UUID 字符串前 8 个字符为纯 hex，不含连字符）
        String traceId = UUID.randomUUID().toString().substring(0, 8);
        MDC.put(TRACE_ID_KEY, traceId);
        try {
            resp.setHeader(TRACE_ID_HEADER, traceId);
            chain.doFilter(req, resp);
        } finally {
            MDC.clear();
        }
    }
}
