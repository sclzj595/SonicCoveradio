package com.soniccoveradio.core.common.exception;

import lombok.Getter;

/**
 * 网易云代理层业务异常
 *
 * <p>对齐 Node 中间层 util/response.js 中 CODE 错误码：
 * <ul>
 *   <li>4001 NETEASE_COOKIE_MISSING / 4007 NETEASE_USER_NOT_BOUND</li>
 *   <li>4002 NETEASE_COOKIE_EXPIRED</li>
 *   <li>4005 NETEASE_API_ERROR</li>
 *   <li>4006 NETEASE_RESTRICTED（版权/VIP 限制）</li>
 * </ul>
 */
@Getter
public class NeteaseProxyException extends RuntimeException {

    /** 业务错误码（与 Node 中间层 CODE 对齐） */
    private final int code;

    public NeteaseProxyException(int code, String msg) {
        super(msg);
        this.code = code;
    }

    public NeteaseProxyException(int code, String msg, Throwable cause) {
        super(msg, cause);
        this.code = code;
    }

    /* ---------- 便捷工厂 ---------- */

    public static NeteaseProxyException notBound() {
        return new NeteaseProxyException(4007, "user not bound to netease");
    }

    public static NeteaseProxyException cookieExpired() {
        return new NeteaseProxyException(4002, "netease cookie expired");
    }

    public static NeteaseProxyException apiError(String msg) {
        return new NeteaseProxyException(4005, msg);
    }

    public static NeteaseProxyException restricted(String msg) {
        return new NeteaseProxyException(4006, msg);
    }
}
