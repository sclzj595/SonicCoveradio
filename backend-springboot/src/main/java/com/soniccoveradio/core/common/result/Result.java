package com.soniccoveradio.core.common.result;

import com.fasterxml.jackson.annotation.JsonInclude;
import lombok.Data;

/**
 * 统一返回体（对齐需求 8.2）
 *
 * <pre>
 * {
 *   "code": 200,
 *   "msg": "success",
 *   "data": {},
 *   "timestamp": 1788666666
 * }
 * </pre>
 */
@Data
@JsonInclude(JsonInclude.Include.NON_NULL)
public class Result<T> {

    private int code;
    private String msg;
    private T data;
    private long timestamp;

    private Result() {
        this.timestamp = System.currentTimeMillis() / 1000;
    }

    public static <T> Result<T> ok(T data) {
        return ok(data, "success");
    }

    public static <T> Result<T> ok(T data, String msg) {
        Result<T> r = new Result<>();
        r.code = 200;
        r.msg = msg;
        r.data = data;
        return r;
    }

    public static <T> Result<T> fail(int code, String msg) {
        Result<T> r = new Result<>();
        r.code = code;
        r.msg = msg;
        return r;
    }

    public static <T> Result<T> fail(int code, String msg, T data) {
        Result<T> r = new Result<>();
        r.code = code;
        r.msg = msg;
        r.data = data;
        return r;
    }

    public boolean isSuccess() {
        return code == 200;
    }
}
