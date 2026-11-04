#include "NetworkService.h"
#include "utils/Logger.hpp"
#include "service/config/ConfigService.h"

#include <QUrl>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QCoreApplication>
#include <QSslError>

// ============================================================
// 构造 / 析构
// ============================================================

NetworkService::NetworkService(ConfigService* config, QObject* parent)
    : QObject(parent)
    , m_config(config)
{
}

NetworkService::~NetworkService()
{
    shutdown();
}

// ============================================================
// 生命周期
// ============================================================

void NetworkService::start(const QString& baseUrl)
{
    if (m_thread) {
        LOG_WARN("[NetSvc]" << "already started");
        return;
    }

    m_baseUrl = baseUrl.isEmpty() ? (m_config ? m_config->apiBaseUrl() : QString()) : baseUrl;
    // ★ 无父对象：QThread 必须无 parent 才能在本 QObject 移入后继续工作
    m_thread = new QThread(nullptr);
    m_thread->setObjectName(QStringLiteral("NetworkIO"));

    // ★ QNetworkAccessManager 必须在网络线程内创建，且无父对象避免跨线程子对象警告
    connect(m_thread, &QThread::started, this, [this]() {
        m_nam = new QNetworkAccessManager(nullptr);
        connect(m_nam, &QNetworkAccessManager::sslErrors, this, [this](QNetworkReply* reply, const QList<QSslError>& errors) {
            QString errStr;
            for (const auto& e : errors) errStr += e.errorString() + "; ";
            LOG_WARN("[NetSvc]" << "SSL error:" << errStr);
            reply->ignoreSslErrors();
        });
        LOG_INFO("[NetSvc]" << "QNetworkAccessManager created on thread:" << QThread::currentThreadId());
        emit ready();
    }, Qt::DirectConnection);

    // 将 this 移入网络线程
    moveToThread(m_thread);
    m_thread->start();

    LOG_INFO("[NetSvc]" << "started, baseUrl=" << m_baseUrl);
}

void NetworkService::shutdown()
{
    if (!m_thread) return;

    m_shuttingDown.storeRelaxed(1);

    cancelAll();

    QMetaObject::invokeMethod(this, [this]() {
        if (m_nam) {
            m_nam->deleteLater();
            m_nam = nullptr;
        }
    }, Qt::BlockingQueuedConnection);

    m_thread->quit();
    if (!m_thread->wait(5000)) {
        LOG_WARN("[NetSvc]" << "thread quit timeout, terminating");
        m_thread->terminate();
        m_thread->wait(3000);
    }
    m_thread->deleteLater();
    m_thread = nullptr;

    LOG_INFO("[NetSvc]" << "shutdown complete");
}

// ============================================================
// Token 管理
// ============================================================

void NetworkService::setToken(const QString& accessToken, const QString& refreshToken, qint64 userId)
{
    QMutexLocker<QMutex> lock(&m_tokenMutex);
    m_accessToken = accessToken;
    m_refreshToken = refreshToken;
    m_userId = userId;
    LOG_INFO("[NetSvc]" << "token updated, userId=" << userId);
}

bool NetworkService::isLoggedIn() const
{
    QMutexLocker<QMutex> lock(&m_tokenMutex);
    return !m_accessToken.isEmpty();
}

qint64 NetworkService::userId() const
{
    QMutexLocker<QMutex> lock(&m_tokenMutex);
    return m_userId;
}

// ============================================================
// ★ 核心：send()
// ============================================================

quint64 NetworkService::send(const NetRequest& request)
{
    if (m_shuttingDown.loadRelaxed()) {
        LOG_WARN("[NetSvc]" << "send rejected: service shutting down");
        return 0;
    }

    QMutexLocker<QMutex> lock(&m_activeMutex);
    quint64 reqId = ++m_reqCounter;

    QMetaObject::invokeMethod(this, [this, reqId, request]() {
        doSend(reqId, request);
    }, Qt::QueuedConnection);

    return reqId;
}

// ★ 实际网络操作（仅在网络线程内执行）
void NetworkService::doSend(quint64 reqId, const NetRequest& request)
{
    if (!m_nam || m_shuttingDown.loadRelaxed()) {
        LOG_WARN("[NetSvc]" << "REQ skip reqId=" << reqId << ": service shutting down");
        return;
    }

    LOG_INFO("[NetSvc]" << "REQ send reqId=" << reqId
             << " path=" << request.path << " tag=" << request.tag
             << " thread=" << QThread::currentThreadId());

    QString fullPath = m_baseUrl + request.path;

    QNetworkRequest req = buildRequest(request);
    QNetworkReply* reply = nullptr;

    switch (request.method) {
    case NetMethod::GET:
        reply = m_nam->get(req);
        break;
    case NetMethod::POST: {
        QByteArray data = QJsonDocument(request.body).toJson(QJsonDocument::Compact);
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        reply = m_nam->post(req, data);
        break;
    }
    case NetMethod::PUT: {
        QByteArray data = QJsonDocument(request.body).toJson(QJsonDocument::Compact);
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        reply = m_nam->put(req, data);
        break;
    }
    case NetMethod::DEL:
        reply = m_nam->deleteResource(req);
        break;
    }

    // ★ reply 的 parent 保持为 QNetworkAccessManager，由 NAM 统一管理生命周期
    //    不调用 setParent(this)，避免扰乱 NAM 内部的 pending replies 追踪

    // 注册活跃请求
    ActiveCtx ctx;
    ctx.requestId = reqId;
    ctx.reply = reply;
    ctx.path = request.path;
    ctx.tag = request.tag;
    ctx.elapsed.start();

    if (request.timeoutMs > 0) {
        ctx.timer = new QTimer(reply);
        ctx.timer->setSingleShot(true);
        quint64 capturedId = reqId;
        connect(ctx.timer, &QTimer::timeout, this, [this, capturedId]() {
            QMutexLocker<QMutex> lock(&m_activeMutex);
            auto it = m_active.find(capturedId);
            if (it != m_active.end() && it->reply) {
                LOG_WARN("[NetSvc]" << "REQ timeout reqId=" << capturedId
                          << " path=" << it->path << " tag=" << it->tag);
                it->reply->abort();
            }
        });
        ctx.timer->start(request.timeoutMs);
    }

    QMutexLocker<QMutex> lock(&m_activeMutex);
    m_active[reqId] = ctx;
    m_pending++;

    // ★ 每个 reply 绑定自己的 finished 处理器，通过 capturedId 关联 m_active
    connect(reply, &QNetworkReply::finished, this, [this, reqId]() {
        QMutexLocker<QMutex> lock(&m_activeMutex);
        auto it = m_active.find(reqId);
        if (it == m_active.end()) return;

        QNetworkReply* r = it->reply;
        if (!r) { lock.unlock(); cleanupReply(reqId); return; }

        if (it->timer) {
            it->timer->stop();
            it->timer->deleteLater();
            it->timer = nullptr;
        }

        int httpStatus = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QByteArray body = r->readAll();
        qint64 elapsedMs = it->elapsed.elapsed();
        QString path = it->path;
        QString tag = it->tag;

        // ★ 网络错误（httpStatus=0 表示连接失败/abort/超时）
        //    打印完整诊断信息：url / error enum / errorString / networkAccessible
        if (httpStatus == 0) {
            QString err = r->errorString();
            QNetworkReply::NetworkError netErr = r->error();
            LOG_WARN("[NetSvc]" << "REQ fail reqId=" << reqId
                      << " path=" << path << " tag=" << tag
                      << " elapsed=" << elapsedMs << "ms"
                      << " url=" << r->url().toString()
                      << " errorCode=" << static_cast<int>(netErr)
                      << " errorStr=" << err);

            NetResponse resp = NetResponse::networkFail(reqId,
                err.isEmpty() ? QStringLiteral("Network unreachable") : err);
            resp.elapsedMs = elapsedMs;
            resp.errorString = err;
            lock.unlock();
            cleanupReply(reqId);
            emit responseReceived(reqId, resp);
            return;
        }

        NetResponse resp;
        resp.requestId = reqId;
        resp.httpStatusCode = httpStatus;
        resp.elapsedMs = elapsedMs;
        resp.rawBody = body;

        if (tag.startsWith("image")) {
            LOG_INFO("[NetSvc]" << "REQ ok reqId=" << reqId
                      << " path=" << path << " tag=" << tag
                      << " http=" << httpStatus
                      << " elapsed=" << elapsedMs << "ms"
                      << " bodySize=" << body.size());
            lock.unlock();
            cleanupReply(reqId);
            emit responseReceived(reqId, resp);
            return;
        }

        QJsonParseError jerr;
        QJsonDocument doc = QJsonDocument::fromJson(body, &jerr);
        if (jerr.error != QJsonParseError::NoError) {
            LOG_WARN("[NetSvc]" << "REQ json-err reqId=" << reqId
                      << " path=" << path << " err=" << jerr.errorString());

            resp.errorString = jerr.errorString();
            lock.unlock();
            cleanupReply(reqId);
            emit responseReceived(reqId, resp);
            return;
        }

        QJsonObject root = doc.object();
        int bizCode = root.value("code").toInt(200);
        QJsonValue dataVal = root.value("data");

        if (bizCode != 200 && root.contains("msg")) {
            QJsonObject data;
            if (dataVal.isObject()) {
                data = dataVal.toObject();
            }
            data["__msg__"] = root.value("msg").toString();
            data["__code__"] = bizCode;
            resp.jsonData = data;

            if (dataVal.isArray()) {
                resp.jsonArray = dataVal.toArray();
            }
        } else {
            if (dataVal.isObject()) {
                resp.jsonData = dataVal.toObject();
            } else if (dataVal.isArray()) {
                resp.jsonArray = dataVal.toArray();
            }
        }

        LOG_INFO("[NetSvc]" << "REQ ok reqId=" << reqId
                  << " path=" << path << " tag=" << tag
                  << " http=" << httpStatus << " biz=" << bizCode
                  << " elapsed=" << elapsedMs << "ms");

        lock.unlock();
        cleanupReply(reqId);
        emit responseReceived(reqId, resp);
    });
}

// ============================================================
// 取消
// ============================================================

void NetworkService::cancelRequest(quint64 requestId)
{
    QMutexLocker<QMutex> lock(&m_activeMutex);
    auto it = m_active.find(requestId);
    if (it == m_active.end()) return;

    LOG_INFO("[NetSvc]" << "REQ cancel reqId=" << requestId
             << " path=" << it->path);
    if (it->reply) it->reply->abort();
    cleanupReply(requestId);
}

void NetworkService::cancelAll()
{
    QMutexLocker<QMutex> lock(&m_activeMutex);
    LOG_INFO("[NetSvc]" << "cancel all, pending=" << m_active.size());
    for (auto it = m_active.begin(); it != m_active.end(); ++it) {
        if (it->reply) {
            it->reply->abort();
            it->reply->deleteLater();
        }
    }
    m_active.clear();
    m_pending = 0;
}

// ============================================================
// Private helpers
// ============================================================

void NetworkService::cleanupReply(quint64 requestId)
{
    QMutexLocker<QMutex> lock(&m_activeMutex);
    auto it = m_active.find(requestId);
    if (it == m_active.end()) return;

    if (it->reply) {
        it->reply->deleteLater();
    }
    m_active.erase(it);
    if (m_pending > 0) m_pending--;
}

QNetworkRequest NetworkService::buildRequest(const NetRequest& req)
{
    QUrl url;
    if (req.path.startsWith("http://") || req.path.startsWith("https://")) {
        url = QUrl(req.path);
    } else {
        url = QUrl(m_baseUrl + req.path);
    }
    QNetworkRequest r(url);
    injectAuthHeaders(r);

    for (auto it = req.extraHeaders.begin(); it != req.extraHeaders.end(); ++it) {
        r.setRawHeader(it.key().toUtf8(), it.value().toUtf8());
    }

    r.setRawHeader("Terminal-Type", "qt");
    r.setTransferTimeout(30000);

    return r;
}

void NetworkService::injectAuthHeaders(QNetworkRequest& req)
{
    QMutexLocker<QMutex> lock(&m_tokenMutex);
    if (!m_accessToken.isEmpty()) {
        req.setRawHeader("Authorization", ("Bearer " + m_accessToken).toUtf8());
    }
    req.setRawHeader("Terminal-Type", "qt");
}

QString NetworkService::fullUrl(const QString& path) const
{
    return m_baseUrl + path;
}
