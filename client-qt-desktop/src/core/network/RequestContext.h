#pragma once

#include <QNetworkReply>
#include <QTimer>
#include <QElapsedTimer>
#include <QJsonObject>
#include <functional>
#include <memory>
#include <QMap>

#include "domain/PlaybackModels.h"   // NetworkResult

using HeaderMap = QMap<QString, QString>;

// ============================================================
// Phase 1：统一请求上下文
//
// 解决当前问题：
//  - reply->deleteLater() 散落在 5 个 lambda 中
//  - 无 per-request timeout（可能导致 requestInFlight 永久 true）
//  - 回调生命周期不透明
//
// 设计原则：
//  - RAII：finishRequest() 作为唯一销毁入口
//  - 幂等：finished 标记防止重复回调
//  - 可追踪：日志中可打印完整 reqId/elapsed/status
// ============================================================

struct RequestContext {
    // ——— 标识 ———
    quint64 requestId = 0;
    QString path;                      // 请求路径（日志用）
    QString method;                    // GET/POST/PUT/DELETE

    // ——— 网络对象 ———
    QNetworkReply* reply = nullptr;
    QTimer* timeoutTimer = nullptr;

    // ——— 请求参数（用于重试）———
    QByteArray body;                   // POST/PUT 请求体
    HeaderMap headers;                 // 请求头

    // ——— 时间追踪 ———
    QElapsedTimer elapsed;
    qint64 timeoutMs = 15000;          // per-request timeout（默认 15s）

    // ——— 生命周期标记 ———
    bool finished = false;             // 已完成（幂等保护）
    bool cancelled = false;            // 是否被主动取消
    bool timedOut = false;             // 是否因超时终止

    // ——— 重试 ———
    int retryCount = 0;                // 当前重试次数
    static constexpr int kMaxRetries = 2;   // 最大重试次数
    qint64 retryDelayMs = 500;         // 初始重试延迟

    /// 标记完成（唯一出口，幂等）
    /// @return true 表示首次完成，false 表示重复调用（被忽略）
    bool markFinished() {
        if (finished) return false;
        finished = true;
        return true;
    }

    /// 检查是否需要取消回调和清理资源
    bool shouldCancel() const {
        return cancelled || timedOut || finished;
    }

    /// 构造 NetworkResult（集中转换）
    NetworkResult toNetworkResult(int httpStatus, const QJsonObject& data) const {
        NetworkResult r;
        r.httpStatusCode = httpStatus;
        r.jsonData = data;
        r.elapsedMs = elapsed.isValid() ? elapsed.elapsed() : 0;
        if (timedOut)
            r.errorString = QStringLiteral("Request timeout (%1ms)").arg(timeoutMs);
        return r;
    }
};

/// 使用 shared_ptr 管理生命周期，防止 lambda 捕获悬空引用
using RequestContextPtr = std::shared_ptr<RequestContext>;

inline RequestContextPtr makeRequestContext(quint64 id, const QString& path,
                                             const QString& method = QStringLiteral("GET"),
                                             qint64 timeoutMs = 15000) {
    auto ctx = std::make_shared<RequestContext>();
    ctx->requestId = id;
    ctx->path = path;
    ctx->method = method;
    ctx->timeoutMs = timeoutMs;
    ctx->elapsed.start();
    return ctx;
}
