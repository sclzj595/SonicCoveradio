#pragma once

#include "WorkerThread.h"
#include "core/network/RequestContext.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include <QMap>
#include <functional>
#include <QTimer>
#include <QElapsedTimer>

// 避开 Q_ARG 宏对含逗号模板参数的解析问题（QMap<QString, QString>）
using HeaderMap = QMap<QString, QString>;

/**
 * @brief 网络请求工作器（v3.0：统一 RequestContext + finishRequest 收口）
 *
 * Phase 1 重构变更：
 *  - 内部使用 RequestContext 替代散落的 reply/timer
 *  - finishRequest() 作为唯一请求结束入口（幂等保护）
 *  - per-request timeout（默认 15s）
 *  - 新增 requestCompleted(NetworkResult) 信号（为 Phase 2 新 API 铺路）
 *  - 旧信号（requestFinished/requestRawFinished/networkError）完全保留
 *
 * 未变：
 *  - 线程模型不变（IO 线程执行 HTTP，QueuedConnection 回主线程）
 *  - Q_INVOKABLE 公共 API 签名不变
 */
class NetworkWorker : public QObject
{
    Q_OBJECT
public:
    explicit NetworkWorker(QObject* parent = nullptr);
    ~NetworkWorker() override;

    /// 设置认证 Token（线程安全，通过 invokeMethod 调用）
    Q_INVOKABLE void setToken(const QString& accessToken, const QString& refreshToken, qint64 userId);
    Q_INVOKABLE bool isLoggedIn() const { return !m_accessToken.isEmpty(); }
    Q_INVOKABLE qint64 userId() const { return m_userId; }

    /// 工作线程就绪标志（事件循环已启动），登录 UI 应等待此信号
    Q_INVOKABLE void emitReady();

    // ====== HTTP 请求（在子线程执行，保留旧 API 签名） ======
    Q_INVOKABLE void doGet(const QString& path, const HeaderMap& extraHeaders);
    Q_INVOKABLE void doGetRaw(const QString& path, const HeaderMap& extraHeaders);
    Q_INVOKABLE void doPost(const QString& path, const QJsonObject& body, const HeaderMap& extraHeaders);
    Q_INVOKABLE void doPut(const QString& path, const QJsonObject& body, const HeaderMap& extraHeaders);
    Q_INVOKABLE void doDelete(const QString& path, const HeaderMap& extraHeaders);

    /// 取消所有进行中的请求（如登出时）
    Q_INVOKABLE void cancelAllRequests();

signals:
    // ====== 旧信号（向后兼容，保留不动） ======
    void requestFinished(int code, QJsonObject data, quint64 requestId);
    void requestRawFinished(int code, QJsonDocument data, quint64 requestId);
    void networkError(quint64 requestId);

    // ====== Phase 1 新增信号 ======
    /// 统一请求完成信号（封装 NetworkResult，替代旧三信号分派）
    void requestCompleted(quint64 requestId, NetworkResult result);

    /// Worker 线程事件循环已就绪（用于 UI 层等待网络层可用）
    void workerReady();

private:
    // ====== 内部实现（v3.0 重构） ======

    /// ★ 唯一请求结束收口（替代所有散落的 reply->deleteLater()）
    void finishRequest(RequestContextPtr ctx, int httpStatus,
                       const QJsonObject& data, const QByteArray& rawBody = {}, bool isRaw = false);

    /// ★ 统一 HTTP 响应处理（消除 doPut/doDelete/executeRequest 中的重复 lambda）
    void processHttpReply(RequestContextPtr ctx);

    /// 设置 per-request timeout timer
    void setupTimeout(RequestContextPtr ctx);

    /// 发送 HTTP 请求通用模板
    void executeRequest(RequestContextPtr ctx, const QUrl& url,
                        const QNetworkRequest& req,
                        const QByteArray& postData = {},
                        bool hasBody = false);

    /// 注入通用 headers（Terminal-Type, Authorization）
    void injectHeaders(QNetworkRequest& req);

    /// 自增请求 ID（旧 API 内部使用）
    quint64 nextRequestId();

    QNetworkAccessManager* m_nam;
    QString m_baseUrl;
    QString m_accessToken;
    QString m_refreshToken;
    qint64 m_userId = 0;

    // 请求追踪：RequestContext 替代旧的 m_activeReplies
    QHash<quint64, RequestContextPtr> m_activeContexts;
    quint64 m_requestIdCounter = 0;

    // 限流
    static constexpr int kMaxConcurrentRequests = 8;
    int m_pendingCount = 0;
};
