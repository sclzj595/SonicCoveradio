#pragma once
/**
 * RAII 事务 —— 沿用 demo 的设计（析构自动回滚），接口收紧：
 *   {
 *       Transaction tx;          // 自动 BEGIN（autocommit=false）
 *       DBUtil::Stmt::execute(tx.conn(), "UPDATE ...", {uid});
 *       DBUtil::Stmt::execute(tx.conn(), "INSERT ...", {...});
 *       tx.commit();             // 显式提交
 *   }                            // 未提交离开作用域 -> 析构自动 ROLLBACK，连接自动归还池
 */
#include <memory>
#include <mysql/mysql.h>

namespace sonic {

class Transaction {
public:
    Transaction();
    ~Transaction(); // 未提交则回滚

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    bool commit() noexcept;
    void rollback() noexcept;
    bool active() const noexcept { return active_; }
    MYSQL* conn() const noexcept { return conn_.get(); }

private:
    std::shared_ptr<MYSQL> conn_; // 持有池连接引用，析构自动归还
    bool active_{false};
};

} // namespace sonic
