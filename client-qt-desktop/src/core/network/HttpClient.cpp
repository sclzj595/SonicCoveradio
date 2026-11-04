#include "HttpClient.h"
#include "core/thread/NetworkWorker.h"
#include "core/thread/WorkerThread.h"
#include "utils/Logger.hpp"

#include <QCoreApplication>

HttpClient::HttpClient(QObject* parent)
    : QObject(parent)
{
    m_baseUrl = QStringLiteral("http://127.0.0.1:8080/api");

    // ====== 创建网络线程 + 工作器 ======
    m_networkThread = new WorkerThread(QStringLiteral("NetworkIO"), this);
    m_worker = new NetworkWorker();
    m_worker->moveToThread(m_networkThread);
    m_networkThread->start();

    // ====== 旧信号连接（向后兼容） ======
    connect(m_worker, &NetworkWorker::requestFinished, this,
            &HttpClient::dispatchLegacyResponse, Qt::QueuedConnection);

    connect(m_worker, &NetworkWorker::requestRawFinished, this,
            &HttpClient::dispatchLegacyRawResponse, Qt::QueuedConnection);

    connect(m_worker, &NetworkWorker::networkError, this,
            &HttpClient::dispatchLegacyError, Qt::QueuedConnection);

    // ====== Phase 1 新信号连接 ======
    connect(m_worker, &NetworkWorker::requestCompleted, this,
            &HttpClient::dispatchNetworkResult, Qt::QueuedConnection);

    // ====== Worker 线程就绪信号 ======
    connect(m_worker, &NetworkWorker::workerReady, this,
            &HttpClient::networkReady, Qt::QueuedConnection);

    // 线程启动后立即触发一次 emitReady，确认事件循环已就绪
    QMetaObject::invokeMethod(m_worker, "emitReady", Qt::QueuedConnection);

    LOG_INFO("[HttpClient]" << "v3.0 network thread started, threadId="
             << m_networkThread->currentThreadId());
}

HttpClient::~HttpClient()
{
    shutdown();
}

void HttpClient::shutdown()
{
    if (m_networkThread) {
        // ★ 使用 QueuedConnection 避免主线程被阻塞，防止 NetworkWorker 事件循环卡住时死锁
        QMetaObject::invokeMethod(m_worker, "cancelAllRequests", Qt::QueuedConnection);
        m_networkThread->quit();
        m_networkThread->wait(5000);
        m_worker->deleteLater();
        m_networkThread->deleteLater();
        m_networkThread = nullptr;
        m_worker = nullptr;
        LOG_INFO("[HttpClient]" << "shutdown complete");
    }
}

// ====== Token 管理 ======
void HttpClient::setToken(const QString& accessToken, const QString& refreshToken, qint64 userId)
{
    QMutexLocker<QMutex> lock(&m_tokenMutex);
    m_accessToken = accessToken;
    m_refreshToken = refreshToken;
    m_userId = userId;
    QMetaObject::invokeMethod(m_worker, "setToken", Qt::QueuedConnection,
                              Q_ARG(QString, accessToken),
                              Q_ARG(QString, refreshToken),
                              Q_ARG(qint64, userId));
}

bool HttpClient::isLoggedIn() const
{
    QMutexLocker<QMutex> lock(&m_tokenMutex);
    return !m_accessToken.isEmpty();
}

QString HttpClient::accessToken() const
{
    QMutexLocker<QMutex> lock(&m_tokenMutex);
    return m_accessToken;
}

qint64 HttpClient::userId() const
{
    QMutexLocker<QMutex> lock(&m_tokenMutex);
    return m_userId;
}

QString HttpClient::baseUrl() const
{
    QMutexLocker<QMutex> lock(&m_tokenMutex);
    return m_baseUrl;
}

void HttpClient::cancelAllRequests()
{
    QMetaObject::invokeMethod(m_worker, "cancelAllRequests", Qt::QueuedConnection);
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    m_callbacks.clear();
    m_reqHeaders.clear();
}

// ============================================================
// 旧回调分派（向后兼容）
// ============================================================

void HttpClient::dispatchLegacyResponse(int code, const QJsonObject& data, quint64 reqId)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    auto it = m_callbacks.find(reqId);
    if (it == m_callbacks.end() || it->type != CallbackEntry::Object) {
        m_callbacks.remove(reqId);
        m_reqHeaders.remove(reqId);
        return;
    }
    if (!it->objCb) {
        m_callbacks.erase(it);
        m_reqHeaders.remove(reqId);
        return;
    }

    auto cb = std::move(it->objCb);
    QObject* target = it->target;
    m_callbacks.erase(it);
    m_reqHeaders.remove(reqId);

    lock.unlock();
    if (target) {
        QMetaObject::invokeMethod(target, [cb = std::move(cb), code, data]() mutable {
            cb(code, data);
        }, Qt::QueuedConnection);
    } else {
        cb(code, data);
    }
}

void HttpClient::dispatchLegacyRawResponse(int code, const QJsonDocument& data, quint64 reqId)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    auto it = m_callbacks.find(reqId);
    if (it != m_callbacks.end() && it->type == CallbackEntry::Document && it->docCb) {
        it->docCb(code, data);
    }
    m_callbacks.remove(reqId);
    m_reqHeaders.remove(reqId);
}

void HttpClient::dispatchLegacyError(quint64 reqId)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    auto it = m_callbacks.find(reqId);
    if (it == m_callbacks.end()) {
        m_reqHeaders.remove(reqId);
        return;
    }

    QObject* target = it->target;

    if (it->type == CallbackEntry::Object) {
        if (it->objCb) {
            auto cb = std::move(it->objCb);
            m_callbacks.erase(it);
            m_reqHeaders.remove(reqId);
            lock.unlock();
            if (target) {
                QMetaObject::invokeMethod(target, [cb = std::move(cb)]() mutable {
                    cb(0, QJsonObject());
                }, Qt::QueuedConnection);
            } else {
                cb(0, QJsonObject());
            }
            return;
        }
    }

    if (it->type == CallbackEntry::Document) {
        if (it->docCb) {
            it->docCb(0, QJsonDocument());
        }
        m_callbacks.erase(it);
        m_reqHeaders.remove(reqId);
        return;
    }

    if (it->type == CallbackEntry::NetCallback) {
        if (it->netCb) {
            auto cb = std::move(it->netCb);
            m_callbacks.erase(it);
            m_reqHeaders.remove(reqId);
            lock.unlock();
            cb(NetworkResult::networkFail(0, QStringLiteral("Network unreachable")));
            return;
        }
    }

    m_callbacks.erase(it);
    m_reqHeaders.remove(reqId);
}

// ============================================================
// Phase 1 新回调分派
// ============================================================

void HttpClient::dispatchNetworkResult(quint64 reqId, const NetworkResult& result)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    auto it = m_callbacks.find(reqId);
    if (it == m_callbacks.end()) {
        m_reqHeaders.remove(reqId);
        return;
    }

    if (it->type == CallbackEntry::NetCallback && it->netCb) {
        auto cb = std::move(it->netCb);
        m_callbacks.erase(it);
        m_reqHeaders.remove(reqId);
        lock.unlock();
        cb(result);
    }
}

// ============================================================
// 旧 API：get（保留不动）
// ============================================================
void HttpClient::get(const QString& path,
                     std::function<void(int, const QJsonObject&)> callback,
                     const HeaderMap& extraHeaders)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    quint64 reqId = nextReqId();
    m_callbacks[reqId] = CallbackEntry::forObject(std::move(callback));
    m_reqHeaders[reqId] = extraHeaders;
    QMetaObject::invokeMethod(m_worker, "doGet", Qt::QueuedConnection,
                              Q_ARG(QString, path),
                              Q_ARG(HeaderMap, extraHeaders));
}

// ============================================================
// Phase 1 新 API：get（NetworkResult 回调）
// ============================================================
void HttpClient::get(const QString& path,
                     std::function<void(const NetworkResult&)> callback,
                     const HeaderMap& extraHeaders)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    quint64 reqId = nextReqId();
    m_callbacks[reqId] = CallbackEntry::forNetResult(std::move(callback));
    m_reqHeaders[reqId] = extraHeaders;
    QMetaObject::invokeMethod(m_worker, "doGet", Qt::QueuedConnection,
                              Q_ARG(QString, path),
                              Q_ARG(HeaderMap, extraHeaders));
}

void HttpClient::getFor(QObject* target, const QString& path,
                        std::function<void(int, const QJsonObject&)> callback,
                        const HeaderMap& extraHeaders)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    quint64 reqId = nextReqId();
    m_callbacks[reqId] = CallbackEntry::forObject(std::move(callback), target);
    m_reqHeaders[reqId] = extraHeaders;
    QMetaObject::invokeMethod(m_worker, "doGet", Qt::QueuedConnection,
                              Q_ARG(QString, path),
                              Q_ARG(HeaderMap, extraHeaders));
}

void HttpClient::getRaw(const QString& path,
                        std::function<void(int, const QJsonDocument&)> callback,
                        const HeaderMap& extraHeaders)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    quint64 reqId = nextReqId();
    m_callbacks[reqId] = CallbackEntry::forDocument(std::move(callback));
    m_reqHeaders[reqId] = extraHeaders;
    QMetaObject::invokeMethod(m_worker, "doGetRaw", Qt::QueuedConnection,
                              Q_ARG(QString, path),
                              Q_ARG(HeaderMap, extraHeaders));
}

void HttpClient::post(const QString& path, const QJsonObject& body,
                      std::function<void(int, const QJsonObject&)> callback,
                      const HeaderMap& extraHeaders)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    quint64 reqId = nextReqId();
    m_callbacks[reqId] = CallbackEntry::forObject(std::move(callback));
    m_reqHeaders[reqId] = extraHeaders;
    QMetaObject::invokeMethod(m_worker, "doPost", Qt::QueuedConnection,
                              Q_ARG(QString, path),
                              Q_ARG(QJsonObject, body),
                              Q_ARG(HeaderMap, extraHeaders));
}

void HttpClient::put(const QString& path, const QJsonObject& body,
                     std::function<void(int, const QJsonObject&)> callback,
                     const HeaderMap& extraHeaders)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    quint64 reqId = nextReqId();
    m_callbacks[reqId] = CallbackEntry::forObject(std::move(callback));
    m_reqHeaders[reqId] = extraHeaders;
    QMetaObject::invokeMethod(m_worker, "doPut", Qt::QueuedConnection,
                              Q_ARG(QString, path),
                              Q_ARG(QJsonObject, body),
                              Q_ARG(HeaderMap, extraHeaders));
}

void HttpClient::del(const QString& path,
                     std::function<void(int, const QJsonObject&)> callback,
                     const HeaderMap& extraHeaders)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    quint64 reqId = nextReqId();
    m_callbacks[reqId] = CallbackEntry::forObject(std::move(callback));
    m_reqHeaders[reqId] = extraHeaders;
    QMetaObject::invokeMethod(m_worker, "doDelete", Qt::QueuedConnection,
                              Q_ARG(QString, path),
                              Q_ARG(HeaderMap, extraHeaders));
}

// ============================================================
// Phase 1 新 API：post / put / del（NetworkResult 回调）
// ============================================================
void HttpClient::post(const QString& path, const QJsonObject& body,
                      std::function<void(const NetworkResult&)> callback,
                      const HeaderMap& extraHeaders)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    quint64 reqId = nextReqId();
    m_callbacks[reqId] = CallbackEntry::forNetResult(std::move(callback));
    m_reqHeaders[reqId] = extraHeaders;
    QMetaObject::invokeMethod(m_worker, "doPost", Qt::QueuedConnection,
                              Q_ARG(QString, path),
                              Q_ARG(QJsonObject, body),
                              Q_ARG(HeaderMap, extraHeaders));
}

void HttpClient::put(const QString& path, const QJsonObject& body,
                     std::function<void(const NetworkResult&)> callback,
                     const HeaderMap& extraHeaders)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    quint64 reqId = nextReqId();
    m_callbacks[reqId] = CallbackEntry::forNetResult(std::move(callback));
    m_reqHeaders[reqId] = extraHeaders;
    QMetaObject::invokeMethod(m_worker, "doPut", Qt::QueuedConnection,
                              Q_ARG(QString, path),
                              Q_ARG(QJsonObject, body),
                              Q_ARG(HeaderMap, extraHeaders));
}

void HttpClient::del(const QString& path,
                     std::function<void(const NetworkResult&)> callback,
                     const HeaderMap& extraHeaders)
{
    QMutexLocker<QMutex> lock(&m_callbackMutex);
    quint64 reqId = nextReqId();
    m_callbacks[reqId] = CallbackEntry::forNetResult(std::move(callback));
    m_reqHeaders[reqId] = extraHeaders;
    QMetaObject::invokeMethod(m_worker, "doDelete", Qt::QueuedConnection,
                              Q_ARG(QString, path),
                              Q_ARG(HeaderMap, extraHeaders));
}
