#pragma once

#include <QObject>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMap>
#include <functional>
#include <memory>
#include <QMutex>

#include "domain/PlaybackModels.h"   // NetworkResult

class NetworkWorker;
class WorkerThread;

// 避开 Q_ARG 宏对含逗号模板参数的解析问题
using HeaderMap = QMap<QString, QString>;

/**
 * @brief HTTP 客户端门面（v3.0：NetworkResult 回调 + 旧 API 并存）
 *
 * Phase 1 重构变更：
 *  - 新增 get/post/put/del 重载，接受 std::function<void(const NetworkResult&)>
 *  - 旧 API std::function<void(int code, const QJsonObject&)> 完全保留
 *  - 新增 requestCompleted 信号连接，路由 NetworkResult 到新回调
 *  - 线程模型不变（Facade 在 UI 线程，委托 NetworkWorker 在 IO 线程）
 *
 * 设计模式：
 *  - Facade：统一入口，隐藏线程通信细节
 *  - Singleton：全局唯一切入点
 *  - Adapter：旧回调 (int,QJsonObject) 兼容新 NetworkResult
 */
class HttpClient : public QObject
{
    Q_OBJECT

public:
    explicit HttpClient(QObject* parent = nullptr);
    ~HttpClient() override;

    void setToken(const QString& accessToken, const QString& refreshToken, qint64 userId = 0);
    bool isLoggedIn() const;
    QString accessToken() const;
    qint64 userId() const;
    QString baseUrl() const;

    // ====== 旧 API（完全保留，向后兼容） ======
    void get(const QString& path, std::function<void(int code, const QJsonObject& data)> callback,
             const HeaderMap& extraHeaders = {});

    void getFor(QObject* target, const QString& path,
                std::function<void(int code, const QJsonObject& data)> callback,
                const HeaderMap& extraHeaders = {});

    void getRaw(const QString& path, std::function<void(int code, const QJsonDocument& data)> callback,
                const HeaderMap& extraHeaders = {});
    void post(const QString& path, const QJsonObject& body,
              std::function<void(int code, const QJsonObject& data)> callback,
              const HeaderMap& extraHeaders = {});
    void put(const QString& path, const QJsonObject& body,
             std::function<void(int code, const QJsonObject& data)> callback,
             const HeaderMap& extraHeaders = {});
    void del(const QString& path, std::function<void(int code, const QJsonObject& data)> callback,
             const HeaderMap& extraHeaders = {});

    // ====== Phase 1 新 API：NetworkResult 回调 ======
    /// 异步 GET，回调接收完整 NetworkResult（含 httpStatusCode/jsonData/elapsedMs/errorString）
    void get(const QString& path, std::function<void(const NetworkResult&)> callback,
             const HeaderMap& extraHeaders);

    /// 异步 POST，回调接收完整 NetworkResult
    void post(const QString& path, const QJsonObject& body,
              std::function<void(const NetworkResult&)> callback,
              const HeaderMap& extraHeaders);

    /// 异步 PUT
    void put(const QString& path, const QJsonObject& body,
             std::function<void(const NetworkResult&)> callback,
             const HeaderMap& extraHeaders);

    /// 异步 DELETE
    void del(const QString& path, std::function<void(const NetworkResult&)> callback,
             const HeaderMap& extraHeaders);

    /// 取消所有进行中的网络请求（登出时调用）
    void cancelAllRequests();

    /// 清理资源（程序退出时调用）
    void shutdown();

signals:
    /// 网络层已就绪（Worker 线程事件循环已启动，可以安全发送请求）
    void networkReady();

private:

    // 请求 ID 生成
    quint64 nextReqId() { return ++m_reqIdCounter; }

    // 回调类型擦除存储（旧 API + 新 API 并存）
    struct CallbackEntry {
        enum Type { Object, Document, NetCallback };
        Type type = Object;
        std::function<void(int, const QJsonObject&)> objCb;
        std::function<void(int, const QJsonDocument&)> docCb;
        std::function<void(const NetworkResult&)> netCb;  // Phase 1 新增
        QObject* target = nullptr;  // getFor 的目标对象

        // MSVC 2019 不支持含 std::function 的聚合初始化，显式构造函数
        CallbackEntry() = default;
        static CallbackEntry forObject(std::function<void(int, const QJsonObject&)> cb,
                                        QObject* tgt = nullptr) {
            CallbackEntry e;
            e.type = Object;
            e.objCb = std::move(cb);
            e.target = tgt;
            return e;
        }
        static CallbackEntry forDocument(std::function<void(int, const QJsonDocument&)> cb) {
            CallbackEntry e;
            e.type = Document;
            e.docCb = std::move(cb);
            return e;
        }
        static CallbackEntry forNetResult(std::function<void(const NetworkResult&)> cb) {
            CallbackEntry e;
            e.type = NetCallback;
            e.netCb = std::move(cb);
            return e;
        }
    };

    // 处理旧信号（向后兼容）
    void dispatchLegacyResponse(int code, const QJsonObject& data, quint64 reqId);
    void dispatchLegacyRawResponse(int code, const QJsonDocument& data, quint64 reqId);
    void dispatchLegacyError(quint64 reqId);

    // Phase 1 新增：处理新信号
    void dispatchNetworkResult(quint64 reqId, const NetworkResult& result);

    QString m_baseUrl;
    QString m_accessToken;
    QString m_refreshToken;
    qint64 m_userId = 0;
    mutable QMutex m_tokenMutex;

    WorkerThread* m_networkThread;
    NetworkWorker* m_worker;

    quint64 m_reqIdCounter = 1;
    QHash<quint64, CallbackEntry> m_callbacks;
    QHash<quint64, HeaderMap> m_reqHeaders;
    mutable QMutex m_callbackMutex;
};
