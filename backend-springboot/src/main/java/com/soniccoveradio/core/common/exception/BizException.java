package com.soniccoveradio.core.common.exception;

import lombok.Getter;

/**
 * 业务异常基类（带业务码）
 *
 * <p>用于「可预期的业务规则违反」，如：用户名已存在、密码错误、账号禁用等。
 * 由 {@link GlobalExceptionHandler} 统一捕获，转成 HTTP 200 + 业务码返回前端
 * （区别于 4xx/5xx，前端按 {@code code} 字段判断业务成败）。
 *
 * <p>业务码段约定（供全项目复用）：
 * <ul>
 *   <li>1xxx —— 账号 / 鉴权</li>
 *   <li>2xxx —— 音乐 / 播放（预留 P1）</li>
 *   <li>3xxx —— 歌单 / 收藏 / 历史（预留 P1）</li>
 *   <li>4xxx —— 网易云代理（见 {@link NeteaseProxyException}）</li>
 * </ul>
 */
@Getter
public class BizException extends RuntimeException {

    private final int code;

    public BizException(int code, String msg) {
        super(msg);
        this.code = code;
    }

    public static BizException of(int code, String msg) {
        return new BizException(code, msg);
    }
}
