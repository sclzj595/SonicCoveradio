/**
 * @file NetworkService.h
 * @brief 网络层唯一入口（工业级单线程 owner）
 *
 * 设计原则：
 *  ① 独占一个 QThread，QNetworkAccessManager 在线程内创建
 *  ② 所有请求通过 send() 单入口，返回 requestId
 *  ③ 响应通过 signal 异步通知（不通过 callback lambda）
 *  ④ QNetworkReply 生命周期完全受控（RAII 接管 + deleteLater）
 *  ⑤ 全链路 requestId 可追踪
 *
 * 禁止：
 *  ✗ Singleton
 *  ✗ 跨线程直接调用（必须 invokeMethod）
 *  ✗ lambda 捕获 reply 裸指针
 *  ✗ 多个对象抢状态
 *
 * 设计模式：
 *   - Facade Pattern：作为网络层的统一入口
 *   - Observer Pattern：通过信号通知响应
 *   - Thread Pool Pattern：单线程处理所有网络请求
 */

#pragma once

#include <QObject>
#include <QThread>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QHash>
#include <QTimer>
#include <QElapsedTimer>
#include <QMutex>
#include <memory>

#include "NetworkTypes.h"

class ConfigService;

/**
 * @class NetworkService
 * @brief 网络层唯一入口
 *
 * 核心特性：
 * - 独占一个 QThread，QNetworkAccessManager 在线程内创建
 * - 所有请求通过 send() 单入口，返回 requestId
 * - 响应通过 signal 异步通知（不通过 callback lambda）
 * - QNetworkReply 生命周期完全受控（RAII 接管 + deleteLater）
 * - 全链路 requestId 可追踪
 * - Token 管理（线程安全）
 * - 请求取消支持
 */
class NetworkService : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(NetworkService)

public:
    /**
     * @brief 构造函数
     * @param config 配置服务（用于获取 baseUrl 和 Token）
     * @param parent 父对象
     */
    explicit NetworkService(ConfigService* config, QObject* parent = nullptr);

    /** @brief 析构函数 */
    ~NetworkService() override;

    // ——— 生命周期 ———

    /**
     * @brief 启动网络线程
     * @param baseUrl 基础 URL（可选，默认从配置获取）
     */
    void start(const QString& baseUrl = QString());

    /** @brief 关闭网络线程，清理资源 */
    void shutdown();

    // ——— Token 管理（线程安全） ———

    /**
     * @brief 设置认证 Token
     * @param accessToken 访问令牌
     * @param refreshToken 刷新令牌
     * @param userId 用户 ID
     */
    Q_INVOKABLE void setToken(const QString& accessToken, const QString& refreshToken, qint64 userId);

    /** @brief 判断是否已登录 */
    bool isLoggedIn() const;

    /** @brief 获取当前用户 ID */
    qint64 userId() const;

    // ——— ★ 核心：唯一请求入口 ———

    /**
     * @brief 发送请求，返回 requestId
     * @param request 请求对象
     * @return 请求 ID（用于追踪和取消）
     *
     * 响应通过 responseReceived / requestFailed 信号通知
     */
    Q_INVOKABLE quint64 send(const NetRequest& request);

    /**
     * @brief 取消指定请求
     * @param requestId 请求 ID
     */
    Q_INVOKABLE void cancelRequest(quint64 requestId);

    /** @brief 取消所有进行中的请求 */
    Q_INVOKABLE void cancelAll();

signals:
    // ——— ★ 响应信号（替代 callback lambda） ———

    /**
     * @brief 请求成功完成（HTTP 有响应，无论业务码）
     * @param requestId 请求 ID
     * @param response 网络响应
     */
    void responseReceived(quint64 requestId, const NetResponse& response);

    /**
     * @brief 请求失败（网络不可达 / 超时 / 被取消）
     * @param requestId 请求 ID
     * @param error 错误信息
     * @param isTimeout 是否超时
     */
    void requestFailed(quint64 requestId, const QString& error, bool isTimeout);

    /** @brief 网络线程就绪 */
    void ready();

private:
    /**
     * @brief 注入认证头
     * @param req 网络请求
     */
    void injectAuthHeaders(QNetworkRequest& req);

    /**
     * @brief 构建网络请求
     * @param req 请求对象
     * @return QNetworkRequest
     */
    QNetworkRequest buildRequest(const NetRequest& req);

    /**
     * @brief 清理请求上下文
     * @param requestId 请求 ID
     */
    void cleanupReply(quint64 requestId);

    /**
     * @brief 构建完整 URL
     * @param path 路径
     * @return 完整 URL
     */
    QString fullUrl(const QString& path) const;

    /**
     * @brief 实际发送请求（在网络线程中执行）
     * @param reqId 请求 ID
     * @param request 请求对象
     */
    void doSend(quint64 reqId, const NetRequest& request);

    /**
     * @struct ActiveCtx
     * @brief 活跃请求上下文
     */
    struct ActiveCtx {
        quint64       requestId;    ///< 请求 ID
        QNetworkReply* reply = nullptr; ///< 网络回复
        QTimer*       timer = nullptr;  ///< 超时定时器
        QElapsedTimer elapsed;     ///< 请求耗时计时器
        QString       path;        ///< 请求路径
        QString       tag;         ///< 请求标签
    };

    QThread* m_thread = nullptr;             ///< 网络线程
    QNetworkAccessManager* m_nam = nullptr;  ///< 网络访问管理器
    QAtomicInt m_shuttingDown{0};           ///< 关闭状态标记

    QHash<quint64, ActiveCtx> m_active;      ///< 活跃请求上下文映射
    quint64 m_reqCounter = 0;                ///< 请求计数器
    mutable QMutex m_activeMutex;            ///< 活跃请求互斥锁

    ConfigService* m_config = nullptr;       ///< 配置服务
    QString m_baseUrl;                       ///< 基础 URL
    QString m_accessToken;                   ///< 访问令牌
    QString m_refreshToken;                  ///< 刷新令牌
    qint64  m_userId = 0;                    ///< 用户 ID
    mutable QMutex m_tokenMutex;             ///< Token 互斥锁

    static constexpr int kMaxConcurrent = 8; ///< 最大并发请求数
    int m_pending = 0;                       ///< 待处理请求数
};