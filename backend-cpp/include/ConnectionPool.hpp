#pragma once
/**
 * MySQL 连接池 —— 基于 demo 版重构，修复项：
 *  1. 移除已废弃的 MYSQL_OPT_RECONNECT（自动重连会丢会话状态），改为 ping 失败重建
 *  2. 取连接时增加 ping 校验（连接在队列中闲置时可能被服务端断开）
 *  3. 新增 min_conn 预热保活、池健康度统计
 *
 * 用法：auto conn = ConnectionPool::instance().acquire();
 *       conn 为 shared_ptr<MYSQL>，析构自动归还（归还前 ping 校验）。
 */
#include <memory>
#include <mutex>
#include <condition_variable>
#include <deque>
#include <chrono>
#include <string>

// 与 mysql.h 中的 typedef 一致，避免头文件污染
typedef struct st_mysql MYSQL;

namespace sonic {

class ConnectionPool {
public:
    struct Options {
        std::string host{"127.0.0.1"};
        unsigned int port{3306};
        std::string user;
        std::string password;
        std::string database;
        int minConn{5};               // 预热连接数
        int maxConn{20};              // 连接上限
        int acquireTimeoutMs{3000};   // 获取连接超时
        int connectTimeoutS{10};      // 建连超时
    };

    struct Stats {
        int total{0};   // 当前连接总数
        int idle{0};    // 空闲连接数
    };

    static ConnectionPool& instance();

    /// 初始化（进程生命周期内只允许调用一次）
    void init(const Options& opts);

    /// 获取连接；超时返回 nullptr（由调用方决定上抛 BizError::serverError）
    std::shared_ptr<MYSQL> acquire();

    Stats stats() const;

private:
    ConnectionPool() = default;
    ~ConnectionPool();

    MYSQL* createConnection();              // 失败抛异常
    static bool ping(MYSQL* conn);
    void destroyConnection(MYSQL* conn);    // 关闭连接并递减计数（调用方需持锁）
    std::shared_ptr<MYSQL> wrap(MYSQL* raw);// 打包 shared_ptr，deleter 负责归还

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<MYSQL*> idle_;
    Options opts_;
    int total_{0};
    bool inited_{false};
};

} // namespace sonic
