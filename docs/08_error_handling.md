# SonicCoveradio 错误处理规范

## 概述

本文档定义了 SonicCoveradio 的错误处理策略，包括后端业务异常体系、全局异常拦截、错误码约定以及前端错误处理规范。

---

## 后端错误处理

### 业务异常基类

```java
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
```

### 错误码约定

| 码段 | 领域 | 示例 |
|------|------|------|
| 1xxx | 账号 / 鉴权 | 1001-未登录, 1002-密码错误, 1003-账号禁用 |
| 2xxx | 音乐 / 播放 | 2001-歌曲不存在, 2002-播放链接过期 |
| 3xxx | 歌单 / 收藏 / 历史 | 3001-歌单不存在, 3002-无权限访问 |
| 4xxx | 网易云代理 | 4001-未登录, 4002-cookie失效 |
| 400 | 参数校验失败 | - |
| 499 | 客户端断开连接 | - |
| 500 | 服务器内部错误 | - |

---

## 全局异常拦截

### GlobalExceptionHandler

```java
@Slf4j
@RestControllerAdvice
public class GlobalExceptionHandler {

    @ExceptionHandler(ClientAbortException.class)
    public ResponseEntity<Result<Void>> handleClientAbort(ClientAbortException e) {
        log.debug("[GlobalEx] ClientAbortException: {}", e.getMessage());
        return ResponseEntity.status(HttpStatus.OK)
                .body(Result.fail(499, "client disconnected"));
    }

    @ExceptionHandler(BizException.class)
    public ResponseEntity<Result<Void>> handleBiz(BizException e) {
        log.warn("[GlobalEx] BizException code={} msg={}", e.getCode(), e.getMessage());
        return ResponseEntity.status(HttpStatus.OK)
                .body(Result.fail(e.getCode(), e.getMessage()));
    }

    @ExceptionHandler(NeteaseProxyException.class)
    public ResponseEntity<Result<Void>> handleNeteaseProxy(NeteaseProxyException e) {
        log.warn("[GlobalEx] NeteaseProxyException code={} msg={}", e.getCode(), e.getMessage());
        HttpStatus httpStatus = (e.getCode() == 4001 || e.getCode() == 4002 || e.getCode() == 4007)
                ? HttpStatus.UNAUTHORIZED : HttpStatus.OK;
        return ResponseEntity.status(httpStatus).body(Result.fail(e.getCode(), e.getMessage()));
    }

    @ExceptionHandler(MethodArgumentNotValidException.class)
    public ResponseEntity<Result<Void>> handleValid(MethodArgumentNotValidException e) {
        String msg = e.getBindingResult().getFieldErrors().stream()
                .map(fe -> fe.getField() + ": " + fe.getDefaultMessage())
                .reduce((a, b) -> a + "; " + b)
                .orElse("参数校验失败");
        log.warn("[GlobalEx] MethodArgumentNotValid {}", msg);
        return ResponseEntity.status(HttpStatus.BAD_REQUEST)
                .body(Result.fail(400, msg));
    }

    @ExceptionHandler(MissingRequestHeaderException.class)
    public ResponseEntity<Result<Void>> handleMissingHeader(MissingRequestHeaderException e) {
        log.warn("[GlobalEx] MissingRequestHeader {}", e.getHeaderName());
        return ResponseEntity.status(HttpStatus.BAD_REQUEST)
                .body(Result.fail(400, "missing required header: " + e.getHeaderName()));
    }

    @ExceptionHandler(IllegalArgumentException.class)
    public ResponseEntity<Result<Void>> handleIllegalArg(IllegalArgumentException e) {
        log.warn("[GlobalEx] IllegalArgument {}", e.getMessage());
        return ResponseEntity.status(HttpStatus.BAD_REQUEST)
                .body(Result.fail(400, e.getMessage()));
    }

    @ExceptionHandler(Exception.class)
    public ResponseEntity<Result<Void>> handleUnknown(Exception e) {
        log.error("[GlobalEx] unknown exception", e);
        return ResponseEntity.status(HttpStatus.INTERNAL_SERVER_ERROR)
                .body(Result.fail(500, "internal error"));
    }
}
```

---

## 前端错误处理

### Vue 错误处理

```javascript
import axios from 'axios'

const request = axios.create({
  baseURL: '/api',
  timeout: 15000
})

request.interceptors.response.use(
  response => {
    const { code, msg, data } = response.data
    if (code !== 0) {
      if (code === 1001 || code === 4001) {
        router.push('/login')
      }
      ElMessage.error(msg)
      return Promise.reject(new Error(msg))
    }
    return data
  },
  error => {
    if (axios.isCancel(error)) {
      return Promise.reject(error)
    }
    const status = error.response?.status
    if (status === 401) {
      router.push('/login')
    } else if (status === 500) {
      ElMessage.error('服务器内部错误')
    } else {
      ElMessage.error(error.message || '请求失败')
    }
    return Promise.reject(error)
  }
)
```

### Qt 错误处理

```cpp
void NetworkService::handleResponse(QNetworkReply* reply) {
    if (reply->error() == QNetworkReply::NoError) {
        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        int code = doc["code"].toInt();
        QString msg = doc["msg"].toString();
        
        if (code != 0) {
            if (code == 1001 || code == 4001) {
                emit sessionExpired();
            }
            emit requestFailed(code, msg);
            return;
        }
        emit requestSuccess(doc["data"]);
    } else {
        QString errorMsg = reply->errorString();
        if (reply->error() == QNetworkReply::TimeoutError) {
            errorMsg = "网络请求超时";
        }
        emit requestFailed(-1, errorMsg);
    }
    reply->deleteLater();
}
```

---

## 错误日志规范

### 后端日志级别

| 级别 | 使用场景 | 示例 |
|------|----------|------|
| DEBUG | 调试信息，生产关闭 | `log.debug("[GlobalEx] ClientAbortException")` |
| WARN | 业务异常，可预期错误 | `log.warn("[GlobalEx] BizException code={}")` |
| ERROR | 系统异常，需要关注 | `log.error("[GlobalEx] unknown exception", e)` |

### 日志格式

```log
[GlobalEx] BizException code=1001 msg=用户未登录
[GlobalEx] NeteaseProxyException code=4002 msg=cookie已失效
[GlobalEx] unknown exception
java.lang.NullPointerException
    at com.soniccoveradio.service.impl.MusicServiceImpl.getMusicById(MusicServiceImpl.java:42)
```

---

## 错误处理审查清单

- ☑ 使用 `BizException` 处理可预期业务错误
- ☑ 错误码遵循 1xxx/2xxx/3xxx/4xxx 约定
- ☑ 全局异常拦截统一处理，避免向前端泄漏 stacktrace
- ☑ `ClientAbortException` 不打印堆栈
- ☑ 参数校验使用 `@Valid` 和 `MethodArgumentNotValidException`
- ☑ 前端统一处理错误码，特殊码（如 1001）跳转登录
- ☑ 网络超时设置合理（推荐 15 秒）
- ☑ 错误日志包含足够上下文信息
- ☑ 未知异常返回通用错误信息，不暴露具体错误