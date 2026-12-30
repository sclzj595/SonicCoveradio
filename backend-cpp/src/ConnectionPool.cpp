#include "ConnectionPool.hpp"
#include <mysql/mysql.h>
#include <stdexcept>
#include <drogon/drogon.h>

namespace sonic {

ConnectionPool& ConnectionPool::instance() {
    static ConnectionPool inst;
    return inst;
}

ConnectionPool::~ConnectionPool() {
    std::lock_guard<std::mutex> lock(mutex_);
    while (!idle_.empty()) {
        mysql_close(idle_.front());
        idle_.pop_front();
    }
}

void ConnectionPool::init(const Options& opts) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (inited_) throw std::logic_error("ConnectionPool::init 重复初始化");
    if (opts.minConn > opts.maxConn) throw std::invalid_argument("minConn > maxConn");

    opts_ = opts;
    // 预热，避免首批请求建连阻塞
    for (int i = 0; i < opts_.minConn; ++i) {
        MYSQL* c = createConnection(); // 无锁调用前提：init 持锁且 createConnection 不回取锁
        idle_.push_back(c);
        ++total_;
    }
    inited_ = true;
    LOG_INFO << "[pool] 已初始化: min=" << opts_.minConn << " max=" << opts_.maxConn
             << " db=" << opts_.database << "@" << opts_.host << ":" << opts_.port;
}

MYSQL* ConnectionPool::createConnection() {
    MYSQL* conn = mysql_init(nullptr);
    if (!conn) throw std::runtime_error("mysql_init 失败");
    mysql_options(conn, MYSQL_OPT_CONNECT_TIMEOUT, &opts_.connectTimeoutS);
    // 字符集对齐 Spring datasource 的 utf8mb4 语义
    mysql_options(conn, MYSQL_SET_CHARSET_NAME, "utf8mb4");
    if (!mysql_real_connect(conn, opts_.host.c_str(), opts_.user.c_str(),
                            opts_.password.c_str(), opts_.database.c_str(),
                            opts_.port, nullptr, 0)) {
        std::string err = mysql_error(conn);
        mysql_close(conn);
        throw std::runtime_error("MySQL 连接失败: " + err);
    }
    return conn;
}

bool ConnectionPool::ping(MYSQL* conn) {
    return conn && mysql_ping(conn) == 0;
}

void ConnectionPool::destroyConnection(MYSQL* conn) {
    mysql_close(conn);
    --total_;
}

std::shared_ptr<MYSQL> ConnectionPool::wrap(MYSQL* raw) {
    // deleter：归还前 ping 校验，失败则销毁并通知等待者
    return std::shared_ptr<MYSQL>(raw, [this](MYSQL* c) {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (ping(c)) {
                idle_.push_back(c);
            } else {
                destroyConnection(c);
            }
        }
        cv_.notify_one();
    });
}

std::shared_ptr<MYSQL> ConnectionPool::acquire() {
    auto deadline = std::chrono::steady_clock::now()
                  + std::chrono::milliseconds(opts_.acquireTimeoutMs);

    std::unique_lock<std::mutex> lock(mutex_);
    while (true) {
        if (!idle_.empty()) {
            MYSQL* c = idle_.front();
            idle_.pop_front();
            // 取出时校验：连接可能在队列闲置期间被服务端断开
            if (ping(c)) {
                lock.unlock();
                return wrap(c);
            }
            destroyConnection(c);
            continue; // 池里可能还有别的连接，继续循环
        }

        if (total_ < opts_.maxConn) {
            MYSQL* c = createConnection();
            ++total_;
            lock.unlock();
            return wrap(c);
        }

        if (cv_.wait_until(lock, deadline) == std::cv_status::timeout) {
            LOG_WARN << "[pool] 获取连接超时(" << opts_.acquireTimeoutMs << "ms)，total=" << total_;
            return nullptr;
        }
    }
}

ConnectionPool::Stats ConnectionPool::stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return {total_, static_cast<int>(idle_.size())};
}

} // namespace sonic
