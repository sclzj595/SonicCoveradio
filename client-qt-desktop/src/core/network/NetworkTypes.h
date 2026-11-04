#pragma once

#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QMap>
#include <QUrl>
#include <QByteArray>

/**
 * @defgroup NetworkTypes 网络层类型定义
 * @brief 值对象（可拷贝、线程安全），与 UI / StateMachine 完全解耦
 * @{
 */

/**
 * @brief HTTP 请求方法
 * @note 命名为 DEL 而非 DELETE 以避免与 Windows.h 的 DELETE 宏冲突
 */
enum class NetMethod { GET, POST, PUT, DEL };

/**
 * @brief 网络请求（值对象）
 *
 * 通过工厂方法 makeGet() / makePost() 创建。
 * requestId 全链路贯穿，用于请求-响应匹配和日志追踪。
 */
struct NetRequest {
    quint64    requestId = 0;       ///< 全链路唯一标识
    NetMethod  method    = NetMethod::GET;
    QString    path;                ///< 相对路径，如 "/music/play/123"
    QJsonObject body;               ///< POST/PUT 请求体
    QMap<QString, QString> extraHeaders;  ///< 额外请求头
    int        timeoutMs = 15000;   ///< 超时毫秒，0 表示不设超时
    QString    tag;                 ///< 日志标签：login/play/search/playlist

    /** @brief 创建 GET 请求 */
    static NetRequest makeGet(quint64 id, const QString& path, const QString& tag = {}) {
        NetRequest r; r.requestId = id; r.method = NetMethod::GET; r.path = path; r.tag = tag; return r;
    }
    /** @brief 创建 POST 请求 */
    static NetRequest makePost(quint64 id, const QString& path, const QJsonObject& body, const QString& tag = {}) {
        NetRequest r; r.requestId = id; r.method = NetMethod::POST; r.path = path; r.body = body; r.tag = tag; return r;
    }
    /** @brief 创建 PUT 请求 */
    static NetRequest makePut(quint64 id, const QString& path, const QJsonObject& body, const QString& tag = {}) {
        NetRequest r; r.requestId = id; r.method = NetMethod::PUT; r.path = path; r.body = body; r.tag = tag; return r;
    }
    /** @brief 创建 DELETE 请求 */
    static NetRequest makeDelete(quint64 id, const QString& path, const QString& tag = {}) {
        NetRequest r; r.requestId = id; r.method = NetMethod::DEL; r.path = path; r.tag = tag; return r;
    }
};

/**
 * @brief 网络响应（值对象）
 *
 * 由 NetworkService 的 doSend() 解析完成后通过 signal 投递。
 * 不持有 QObject / QNetworkReply，可安全跨线程复制。
 */
struct NetResponse {
    quint64    requestId      = 0;       ///< 对应的请求 ID
    int        httpStatusCode = 0;       ///< HTTP 状态码（0 = 网络层失败）
    QJsonObject jsonData;                ///< 响应 JSON 对象（后端统一 Result<T> 包装的 data 字段）
    QJsonArray  jsonArray;              ///< 响应 JSON 数组（data 直接是数组时）
    QByteArray  rawBody;                ///< 原始响应体（调试用）
    qint64     elapsedMs      = 0;      ///< 请求耗时（ms）
    QString    errorString;             ///< 错误描述
    bool       isTimeout      = false;  ///< 是否超时

    /** @brief HTTP 状态码是否在 2xx 范围内 */
    bool isHttpOk()      const { return httpStatusCode >= 200 && httpStatusCode < 300; }
    /** @brief 是否为网络层失败（连接失败 / 超时 / abort） */
    bool isNetworkFail() const { return httpStatusCode == 0 || isTimeout; }

    /**
     * @brief 统一数组获取
     *
     * 兼容后端多种返回格式：
     *   - @c data 直接是数组：  @c {"code":200, "data":[...]}
     *   - @c data 是对象内嵌：  @c {"code":200, "data":{"list":[...]}}
     *   - @c data 包裹 rows：   @c {"code":200, "data":{"rows":[...]}}
     *   - @c data 包裹 data：   @c {"code":200, "data":{"data":[...]}}
     *
     * 优先级：jsonArray → jsonData["list"] → jsonData["rows"] → jsonData["data"]
     *
     * @return 解析后的数组，未找到则返回空 QJsonArray
     */
    QJsonArray arrayData() const {
        if (!jsonArray.isEmpty()) return jsonArray;
        if (jsonData.contains("list") && jsonData["list"].isArray())
            return jsonData["list"].toArray();
        if (jsonData.contains("rows") && jsonData["rows"].isArray())
            return jsonData["rows"].toArray();
        if (jsonData.contains("data") && jsonData["data"].isArray())
            return jsonData["data"].toArray();
        return {};
    }

    /** @brief 创建成功响应（对象格式） */
    static NetResponse ok(quint64 reqId, int httpCode, const QJsonObject& data, qint64 ms) {
        NetResponse r; r.requestId = reqId; r.httpStatusCode = httpCode; r.jsonData = data; r.elapsedMs = ms; return r;
    }
    /** @brief 创建成功响应（数组格式） */
    static NetResponse okArray(quint64 reqId, int httpCode, const QJsonArray& data, qint64 ms) {
        NetResponse r; r.requestId = reqId; r.httpStatusCode = httpCode; r.jsonArray = data; r.elapsedMs = ms; return r;
    }
    /** @brief 创建超时响应 */
    static NetResponse timeout(quint64 reqId, int timeoutMs) {
        NetResponse r; r.requestId = reqId; r.isTimeout = true; r.errorString = QString("timeout %1ms").arg(timeoutMs); return r;
    }
    /** @brief 创建网络失败响应 */
    static NetResponse networkFail(quint64 reqId, const QString& err) {
        NetResponse r; r.requestId = reqId; r.errorString = err; return r;
    }
};

/** @} */ // end of NetworkTypes
