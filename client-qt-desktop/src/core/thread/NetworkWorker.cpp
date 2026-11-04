#include "NetworkWorker.h"
#include "utils/Logger.hpp"

#include <QUrl>
#include <QNetworkRequest>
#include <QJsonParseError>
#include <QSslError>

NetworkWorker::NetworkWorker(QObject* parent)
    : QObject(parent)
    // QNetworkAccessManager 必须在使用它的线程中创建（Worker 线程），
    // 不能在主线程构造后 moveToThread。交由 emitReady() 延迟创建。
    , m_nam(nullptr)
{
    m_baseUrl = QStringLiteral("http://127.0.0.1:8080/api");
    LOG_INFO("[NetworkWorker]" << "v3.0 created on thread:" << QThread::currentThreadId());
}

NetworkWorker::~NetworkWorker()
{
    cancelAllRequests();
}

void NetworkWorker::emitReady()
{
    // ★ 在 Worker 线程创建 QNetworkAccessManager，避免跨线程 lazy init 导致首次请求 5 秒延迟
    if (!m_nam) {
        m_nam = new QNetworkAccessManager(this);
        // SSL 错误处理：开发环境（自签名证书）忽略，生产环境应配置 CA 证书
        connect(m_nam, &QNetworkAccessManager::sslErrors, this,
            [](QNetworkReply* reply, const QList<QSslError>& errors) {
                QString errStr;
                for (const auto& e : errors) errStr += e.errorString() + "; ";
                LOG_WARN("[NetworkWorker]" << "SSL error:" << errStr);
                reply->ignoreSslErrors();
            });
        LOG_INFO("[NetworkWorker]" << "QNetworkAccessManager created on worker thread:" << QThread::currentThreadId());
    }
    LOG_INFO("[NetworkWorker]" << "worker ready, threadId=" << QThread::currentThreadId());
    emit workerReady();
}

quint64 NetworkWorker::nextRequestId()
{
    return ++m_requestIdCounter;
}

void NetworkWorker::setToken(const QString& accessToken, const QString& refreshToken, qint64 userId)
{
    m_accessToken = accessToken;
    m_refreshToken = refreshToken;
    m_userId = userId;
    LOG_INFO("[NetworkWorker]" << "token updated, userId=" << userId);
}

void NetworkWorker::injectHeaders(QNetworkRequest& req)
{
    req.setRawHeader("Terminal-Type", "qt");
    if (!m_accessToken.isEmpty())
        req.setRawHeader("Authorization", ("Bearer " + m_accessToken).toUtf8());
}

void NetworkWorker::cancelAllRequests()
{
    LOG_INFO("[NetworkWorker]" << "cancelling" << m_activeContexts.size() << "active requests");
    for (auto it = m_activeContexts.begin(); it != m_activeContexts.end(); ++it) {
        auto& ctx = it.value();
        if (ctx) {
            ctx->cancelled = true;
            if (ctx->reply) {
                ctx->reply->abort();
            }
            if (ctx->timeoutTimer) {
                ctx->timeoutTimer->stop();
            }
        }
    }
    // abort 会触发 finished 信号，finishRequest 自动清理
    m_pendingCount = 0;
}

// ============================================================
// ★ 唯一收口：所有请求结束都必须经过此函数
// ============================================================
void NetworkWorker::finishRequest(RequestContextPtr ctx, int httpStatus,
                                   const QJsonObject& data, const QByteArray& rawBody, bool isRaw)
{
    if (!ctx->markFinished()) {
        LOG_DEBUG("[NetworkWorker]" << "finishRequest ignored (already finished)"
                  << " reqId=" << ctx->requestId << " path=" << ctx->path);
        return;
    }

    if (ctx->timeoutTimer) {
        ctx->timeoutTimer->stop();
        ctx->timeoutTimer->deleteLater();
        ctx->timeoutTimer = nullptr;
    }

    if (ctx->reply) {
        ctx->reply->deleteLater();
        ctx->reply = nullptr;
    }

    m_activeContexts.remove(ctx->requestId);
    if (m_pendingCount > 0) m_pendingCount--;

    NetworkResult result = ctx->toNetworkResult(httpStatus, data);
    if (!rawBody.isEmpty()) result.rawBody = rawBody;

    if (result.isNetworkError() && ctx->retryCount < RequestContext::kMaxRetries) {
        ctx->retryCount++;
        qint64 delay = ctx->retryDelayMs * (1 << (ctx->retryCount - 1));
        LOG_INFO("[NetworkWorker]" << "retrying request"
                  << " reqId=" << ctx->requestId
                  << " path=" << ctx->path
                  << " method=" << ctx->method
                  << " attempt=" << ctx->retryCount
                  << " delay=" << delay << "ms");

        ctx->finished = false;
        ctx->elapsed.restart();
        QTimer::singleShot(static_cast<int>(delay), this, [this, ctx]() {
            if (ctx->cancelled) return;
            QUrl url(m_baseUrl + ctx->path);
            QNetworkRequest req(url);
            injectHeaders(req);
            for (auto it = ctx->headers.begin(); it != ctx->headers.end(); ++it)
                req.setRawHeader(it.key().toUtf8(), it.value().toUtf8());

            bool hasBody = !ctx->body.isEmpty();
            if (ctx->method == "POST") {
                req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
                executeRequest(ctx, url, req, ctx->body, hasBody);
            } else if (ctx->method == "PUT") {
                req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
                ctx->reply = m_nam->put(req, ctx->body);
                m_activeContexts[ctx->requestId] = ctx;
                m_pendingCount++;
                setupTimeout(ctx);
                connect(ctx->reply, &QNetworkReply::finished, this, [this, ctx]() {
                    processHttpReply(ctx);
                });
            } else if (ctx->method == "DELETE") {
                ctx->reply = m_nam->deleteResource(req);
                m_activeContexts[ctx->requestId] = ctx;
                m_pendingCount++;
                setupTimeout(ctx);
                connect(ctx->reply, &QNetworkReply::finished, this, [this, ctx]() {
                    processHttpReply(ctx);
                });
            } else {
                executeRequest(ctx, url, req);
            }
        });
        return;
    }

    ctx->retryCount = 0;

    if (isRaw) {
        QJsonDocument outDoc;
        if (!rawBody.isEmpty()) {
            QJsonParseError err;
            QJsonDocument doc = QJsonDocument::fromJson(rawBody, &err);
            if (err.error == QJsonParseError::NoError) {
                QJsonObject root = doc.object();
                QJsonValue dataVal = root.value("data");
                if (dataVal.isArray())
                    outDoc = QJsonDocument(dataVal.toArray());
                else if (dataVal.isObject())
                    outDoc = QJsonDocument(dataVal.toObject());
                else
                    outDoc = doc;
            }
        }
        emit requestRawFinished(httpStatus, outDoc, ctx->requestId);
    } else {
        if (result.isNetworkError()) {
            LOG_WARN("[NetworkWorker]" << "networkError"
                      << " reqId=" << ctx->requestId
                      << " path=" << ctx->path
                      << " elapsed=" << result.elapsedMs << "ms"
                      << (ctx->timedOut ? " timeout" : "")
                      << (ctx->cancelled ? " cancelled" : ""));
            emit networkError(ctx->requestId);
        } else {
            emit requestFinished(httpStatus, data, ctx->requestId);
        }
    }

    emit requestCompleted(ctx->requestId, result);
}

// ============================================================
// Per-request timeout
// ============================================================
void NetworkWorker::setupTimeout(RequestContextPtr ctx)
{
    if (ctx->timeoutMs <= 0) return;
    if (!ctx->reply) return;

    // timer 作为 reply 的子对象，reply 销毁时自动销毁
    ctx->timeoutTimer = new QTimer(ctx->reply);
    ctx->timeoutTimer->setSingleShot(true);

    // 用 weak_ptr 捕获，防止 ctx 已销毁
    std::weak_ptr<RequestContext> weakCtx = ctx;
    connect(ctx->timeoutTimer, &QTimer::timeout, ctx->reply, [this, weakCtx]() {
        auto ctx = weakCtx.lock();
        if (!ctx || ctx->finished) return;

        ctx->timedOut = true;
        LOG_WARN("[NetworkWorker]" << "request timeout"
                  << " reqId=" << ctx->requestId
                  << " path=" << ctx->path
                  << " timeoutMs=" << ctx->timeoutMs);

        if (ctx->reply) {
            ctx->reply->abort();  // abort 触发 finished → finishRequest
        }
    });

    ctx->timeoutTimer->start(static_cast<int>(ctx->timeoutMs));
}

// ============================================================
// 通用 HTTP 请求模板
// ============================================================
void NetworkWorker::executeRequest(RequestContextPtr ctx, const QUrl& url,
                                    const QNetworkRequest& req,
                                    const QByteArray& postData, bool hasBody)
{
    // 防御：m_nam 由 emitReady() 在工作线程延迟创建，极端情况下可能尚未就绪
    if (!m_nam) {
        m_nam = new QNetworkAccessManager(this);
        connect(m_nam, &QNetworkAccessManager::sslErrors, this,
            [](QNetworkReply* reply, const QList<QSslError>& errors) {
                QString errStr;
                for (const auto& e : errors) errStr += e.errorString() + "; ";
                LOG_WARN("[NetworkWorker]" << "SSL error:" << errStr);
                reply->ignoreSslErrors();
            });
        LOG_WARN("[NetworkWorker]" << "QNetworkAccessManager lazy-created in executeRequest");
    }

    // 线程安全验证日志（仅首次打印）
    static bool s_diagOnce = false;
    if (!s_diagOnce) {
        s_diagOnce = true;
        LOG_INFO("[NetworkWorker]" << "executeRequest on thread:" << QThread::currentThreadId()
                 << " (should differ from main thread ID)");
    }

    QNetworkReply* reply = nullptr;
    if (hasBody) {
        reply = m_nam->post(req, postData);
    } else {
        reply = m_nam->get(req);
    }

    ctx->reply = reply;
    m_activeContexts[ctx->requestId] = ctx;
    m_pendingCount++;

    // per-request timeout
    setupTimeout(ctx);

    // 请求完成回调（不再散落 deleteLater）
    connect(reply, &QNetworkReply::finished, this, [this, ctx, reply]() {
        // 已处理过（如被 timeout 先触发）则忽略
        if (ctx->finished) return;

        // ★ 读取前检查网络层错误（超时/断连/DNS 失败等）
        if (reply->error() != QNetworkReply::NoError && reply->error() != QNetworkReply::OperationCanceledError) {
            LOG_WARN("[NetworkWorker]" << "reply error:" << reply->errorString()
                      << " reqId=" << ctx->requestId
                      << " path=" << ctx->path);
        }

        int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QByteArray body = reply->readAll();

        if (httpStatus == 0) {
            finishRequest(ctx, 0, {}, body);
            return;
        }

        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(body, &err);
        if (err.error != QJsonParseError::NoError) {
            LOG_WARN("[NetworkWorker]" << "JSON parse error:" << err.errorString()
                      << " reqId=" << ctx->requestId);
            finishRequest(ctx, httpStatus, {}, body);
            return;
        }

        QJsonObject root = doc.object();
        int code = root.value("code").toInt(200);
        QJsonObject data = root.value("data").toObject();
        if (code != 200 && root.contains("msg")) {
            data["msg"] = root.value("msg").toString();
            data["code"] = code;
        }

        finishRequest(ctx, code, data, body);
    });
}

// ============================================================
// GET（保留旧 API 签名）
// ============================================================
void NetworkWorker::doGet(const QString& path, const HeaderMap& extraHeaders)
{
    quint64 reqId = nextRequestId();
    auto ctx = makeRequestContext(reqId, path, "GET");
    ctx->headers = extraHeaders;
    QUrl url(m_baseUrl + path);

    QNetworkRequest req(url);
    injectHeaders(req);
    for (auto it = extraHeaders.begin(); it != extraHeaders.end(); ++it)
        req.setRawHeader(it.key().toUtf8(), it.value().toUtf8());

    executeRequest(ctx, url, req);
}

void NetworkWorker::doGetRaw(const QString& path, const HeaderMap& extraHeaders)
{
    quint64 reqId = nextRequestId();
    auto ctx = makeRequestContext(reqId, path, "GET");
    ctx->headers = extraHeaders;
    QUrl url(m_baseUrl + path);

    QNetworkRequest req(url);
    injectHeaders(req);
    for (auto it = extraHeaders.begin(); it != extraHeaders.end(); ++it)
        req.setRawHeader(it.key().toUtf8(), it.value().toUtf8());

    ctx->reply = m_nam->get(req);
    m_activeContexts[ctx->requestId] = ctx;
    m_pendingCount++;
    setupTimeout(ctx);

    connect(ctx->reply, &QNetworkReply::finished, this, [this, ctx]() {
        if (ctx->finished) return;
        QNetworkReply* reply = ctx->reply;

        if (reply->error() != QNetworkReply::NoError && reply->error() != QNetworkReply::OperationCanceledError) {
            LOG_WARN("[NetworkWorker]" << "reply error (raw):" << reply->errorString()
                      << " reqId=" << ctx->requestId
                      << " path=" << ctx->path);
        }

        int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QByteArray body = reply->readAll();

        if (httpStatus == 0) {
            finishRequest(ctx, 0, {}, body, true);
            return;
        }

        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(body, &err);
        if (err.error != QJsonParseError::NoError) {
            LOG_WARN("[NetworkWorker]" << "JSON parse error (raw):" << err.errorString()
                      << " reqId=" << ctx->requestId);
            finishRequest(ctx, httpStatus, {}, body, true);
            return;
        }

        QJsonObject root = doc.object();
        int code = root.value("code").toInt(200);
        QJsonObject data = root.value("data").toObject();
        if (code != 200 && root.contains("msg")) {
            data["msg"] = root.value("msg").toString();
            data["code"] = code;
        }
        finishRequest(ctx, code, data, body, true);
    });
}

// ============================================================
// POST
// ============================================================
void NetworkWorker::doPost(const QString& path, const QJsonObject& body, const HeaderMap& extraHeaders)
{
    quint64 reqId = nextRequestId();
    auto ctx = makeRequestContext(reqId, path, "POST");
    ctx->headers = extraHeaders;
    QUrl url(m_baseUrl + path);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    injectHeaders(req);
    for (auto it = extraHeaders.begin(); it != extraHeaders.end(); ++it)
        req.setRawHeader(it.key().toUtf8(), it.value().toUtf8());

    QByteArray data = QJsonDocument(body).toJson(QJsonDocument::Compact);
    ctx->body = data;
    executeRequest(ctx, url, req, data, true);
}

// ============================================================
// PUT
// ============================================================
void NetworkWorker::doPut(const QString& path, const QJsonObject& body, const HeaderMap& extraHeaders)
{
    quint64 reqId = nextRequestId();
    auto ctx = makeRequestContext(reqId, path, "PUT");
    ctx->headers = extraHeaders;
    QUrl url(m_baseUrl + path);

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    injectHeaders(req);
    for (auto it = extraHeaders.begin(); it != extraHeaders.end(); ++it)
        req.setRawHeader(it.key().toUtf8(), it.value().toUtf8());

    QByteArray data = QJsonDocument(body).toJson(QJsonDocument::Compact);
    ctx->body = data;

    ctx->reply = m_nam->put(req, data);
    m_activeContexts[ctx->requestId] = ctx;
    m_pendingCount++;
    setupTimeout(ctx);

    connect(ctx->reply, &QNetworkReply::finished, this, [this, ctx]() {
        processHttpReply(ctx);
    });
}

// ============================================================
// DELETE
// ============================================================
void NetworkWorker::doDelete(const QString& path, const HeaderMap& extraHeaders)
{
    quint64 reqId = nextRequestId();
    auto ctx = makeRequestContext(reqId, path, "DELETE");
    ctx->headers = extraHeaders;
    QUrl url(m_baseUrl + path);

    QNetworkRequest req(url);
    injectHeaders(req);
    for (auto it = extraHeaders.begin(); it != extraHeaders.end(); ++it)
        req.setRawHeader(it.key().toUtf8(), it.value().toUtf8());

    ctx->reply = m_nam->deleteResource(req);
    m_activeContexts[ctx->requestId] = ctx;
    m_pendingCount++;
    setupTimeout(ctx);

    connect(ctx->reply, &QNetworkReply::finished, this, [this, ctx]() {
        processHttpReply(ctx);
    });
}

// ★ 统一 HTTP 响应处理（消除 doPut/doDelete/executeRequest 30行重复×3）
void NetworkWorker::processHttpReply(RequestContextPtr ctx)
{
    if (!ctx->markFinished()) {
        LOG_DEBUG("[NetworkWorker]" << "processHttpReply ignored (already finished)"
                  << " reqId=" << ctx->requestId << " path=" << ctx->path);
        return;
    }

    if (ctx->timeoutTimer) {
        ctx->timeoutTimer->stop();
        ctx->timeoutTimer->deleteLater();
        ctx->timeoutTimer = nullptr;
    }

    QNetworkReply* reply = ctx->reply;

    // ★ 读取前检查网络层错误
    if (reply->error() != QNetworkReply::NoError && reply->error() != QNetworkReply::OperationCanceledError) {
        LOG_WARN("[NetworkWorker]" << "reply error:" << reply->errorString()
                  << " reqId=" << ctx->requestId
                  << " path=" << ctx->path);
    }

    int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    QByteArray body = reply->readAll();

    if (ctx->reply) {
        ctx->reply->deleteLater();
        ctx->reply = nullptr;
    }
    m_activeContexts.remove(ctx->requestId);
    if (m_pendingCount > 0) m_pendingCount--;

    if (httpStatus == 0) {
        finishRequest(ctx, 0, {}, body);
        return;
    }

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(body, &err);
    if (err.error != QJsonParseError::NoError) {
        finishRequest(ctx, httpStatus, {}, body);
        return;
    }

    QJsonObject root = doc.object();
    int code = root.value("code").toInt(200);
    QJsonObject data = root.value("data").toObject();
    if (code != 200 && root.contains("msg")) {
        data["msg"] = root.value("msg").toString();
        data["code"] = code;
    }
    finishRequest(ctx, code, data, body);
}
