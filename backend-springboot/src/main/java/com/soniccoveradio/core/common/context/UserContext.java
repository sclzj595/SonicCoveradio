package com.soniccoveradio.core.common.context;

/**
 * 当前请求用户上下文（ThreadLocal 持有）
 *
 * <p>由 {@link com.soniccoveradio.common.filter.JwtAuthFilter} 在请求开始时填充，
 * 请求结束时清理。Service / Controller 可直接通过 {@link #getUserId()} 取当前用户 ID，
 * 无需逐层透传。
 *
 * <p>同时持有 Terminal-Type（web / qt / mini），用于终端分流。
 */
public final class UserContext {

    private static final ThreadLocal<Long> USER_ID = new ThreadLocal<>();
    private static final ThreadLocal<String> USERNAME = new ThreadLocal<>();
    private static final ThreadLocal<String> TERMINAL = new ThreadLocal<>();

    private UserContext() {}

    public static void setUserId(Long userId) {
        USER_ID.set(userId);
    }

    public static Long getUserId() {
        return USER_ID.get();
    }

    /** 优先返回 UserContext 的 userId；为 null 时返回 fallbackHeader（兼容调试） */
    public static Long getUserIdOr(Long fallbackHeader) {
        Long ctx = USER_ID.get();
        return ctx != null ? ctx : fallbackHeader;
    }

    public static void setUsername(String username) {
        USERNAME.set(username);
    }

    public static String getUsername() {
        return USERNAME.get();
    }

    public static void setTerminal(String terminal) {
        TERMINAL.set(terminal);
    }

    public static String getTerminal() {
        return TERMINAL.get();
    }

    public static void clear() {
        USER_ID.remove();
        USERNAME.remove();
        TERMINAL.remove();
    }
}
