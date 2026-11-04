package com.soniccoveradio.core.common.exception;

import com.soniccoveradio.core.common.result.Result;
import lombok.extern.slf4j.Slf4j;
import org.apache.catalina.connector.ClientAbortException;
import org.springframework.http.HttpStatus;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.MethodArgumentNotValidException;
import org.springframework.web.bind.MissingRequestHeaderException;
import org.springframework.web.bind.annotation.ExceptionHandler;
import org.springframework.web.bind.annotation.RestControllerAdvice;

/**
 * 全局异常处理
 *
 * <p>统一把异常转成 {@link Result} 返回，避免向前端泄漏 stacktrace。
 * <p>特别过滤 ClientAbortException（客户端断开连接）和 4004（二维码会话过期）不打印堆栈。
 */
@Slf4j
@RestControllerAdvice
public class GlobalExceptionHandler {

    /**
     * 客户端主动断开连接（如关闭页面、刷新等），不视为服务端错误，不打印堆栈
     */
    @ExceptionHandler(ClientAbortException.class)
    public ResponseEntity<Result<Void>> handleClientAbort(ClientAbortException e) {
        // 仅 debug 级别记录，不打印异常堆栈
        log.debug("[GlobalEx] ClientAbortException: {}", e.getMessage());
        return ResponseEntity.status(HttpStatus.OK).body(Result.fail(499, "client disconnected"));
    }

    /**
     * 通用业务异常（账号/音乐/歌单等领域）：HTTP 200 + 业务码返回，前端按 code 判断
     */
    @ExceptionHandler(BizException.class)
    public ResponseEntity<Result<Void>> handleBiz(BizException e) {
        log.warn("[GlobalEx] BizException code={} msg={}", e.getCode(), e.getMessage());
        return ResponseEntity.status(HttpStatus.OK).body(Result.fail(e.getCode(), e.getMessage()));
    }

    /**
     * 网易云代理层业务异常：使用其携带的业务码
     */
    @ExceptionHandler(NeteaseProxyException.class)
    public ResponseEntity<Result<Void>> handleNeteaseProxy(NeteaseProxyException e) {
        log.warn("[GlobalEx] NeteaseProxyException code={} msg={}", e.getCode(), e.getMessage());
        HttpStatus httpStatus = (e.getCode() == 4001 || e.getCode() == 4002 || e.getCode() == 4007)
                ? HttpStatus.UNAUTHORIZED : HttpStatus.OK;
        return ResponseEntity.status(httpStatus).body(Result.fail(e.getCode(), e.getMessage()));
    }

    /**
     * 参数校验失败（@Valid 触发）
     */
    @ExceptionHandler(MethodArgumentNotValidException.class)
    public ResponseEntity<Result<Void>> handleValid(MethodArgumentNotValidException e) {
        String detail = e.getBindingResult().getFieldErrors().stream()
                .map(fe -> fe.getField() + ": " + fe.getDefaultMessage())
                .reduce((a, b) -> a + "; " + b)
                .orElse("");
        log.warn("[GlobalEx] MethodArgumentNotValid {}", detail);
        return ResponseEntity.status(HttpStatus.BAD_REQUEST)
                .body(Result.fail(400, "参数校验失败: " + detail));
    }

    /**
     * 缺少必填请求头（如 X-Platform-User-Id）
     */
    @ExceptionHandler(MissingRequestHeaderException.class)
    public ResponseEntity<Result<Void>> handleMissingHeader(MissingRequestHeaderException e) {
        log.warn("[GlobalEx] MissingRequestHeader {}", e.getHeaderName());
        return ResponseEntity.status(HttpStatus.BAD_REQUEST)
                .body(Result.fail(400, "missing required header: " + e.getHeaderName()));
    }

    /**
     * 参数非法
     */
    @ExceptionHandler(IllegalArgumentException.class)
    public ResponseEntity<Result<Void>> handleIllegalArg(IllegalArgumentException e) {
        log.warn("[GlobalEx] IllegalArgument {}", e.getMessage());
        return ResponseEntity.status(HttpStatus.BAD_REQUEST)
                .body(Result.fail(400, e.getMessage()));
    }

    /**
     * 兜底：未知异常
     * <p>注意：4004（二维码会话过期）已在 Controller 层处理，此处兜底不包含 4004 堆栈
     */
    @ExceptionHandler(Exception.class)
    public ResponseEntity<Result<Void>> handleUnknown(Exception e) {
        log.error("[GlobalEx] unknown exception", e);
        return ResponseEntity.status(HttpStatus.INTERNAL_SERVER_ERROR)
                .body(Result.fail(500, "internal error"));
    }
}
