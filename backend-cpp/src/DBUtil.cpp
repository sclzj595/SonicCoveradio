#include "DBUtil.hpp"
#include "ConnectionPool.hpp"
#include "BizError.hpp"
#include <mysql/mysql.h>
#include <stdexcept>
#include <cstring>
#include <drogon/drogon.h>

namespace sonic {

// ============================ Binder（修复版参数绑定） ============================

void Binder::bind(MYSQL_STMT* stmt, const DbParams& params) {
    const size_t n = params.size();
    binds.resize(n);
    lengths.resize(n);
    isNulls.resize(n);
    strHold.reserve(n);
    intHold.reserve(n);
    dblHold.reserve(n);

    for (size_t i = 0; i < n; ++i) {
        MYSQL_BIND& b = binds[i];
        std::memset(&b, 0, sizeof(b));
        std::visit([&](auto&& v) {
            using T = std::decay_t<decltype(v)>;
            if constexpr (std::is_same_v<T, std::monostate>) {
                b.buffer_type = MYSQL_TYPE_NULL;
                isNulls[i] = 1;
                b.is_null = &isNulls[i];
            } else if constexpr (std::is_same_v<T, std::int64_t>) {
                intHold.push_back(v);
                b.buffer_type = MYSQL_TYPE_LONGLONG;
                b.buffer = &intHold.back();
            } else if constexpr (std::is_same_v<T, double>) {
                dblHold.push_back(v);
                b.buffer_type = MYSQL_TYPE_DOUBLE;
                b.buffer = &dblHold.back();
            } else { // std::string
                strHold.push_back(v);
                b.buffer_type = MYSQL_TYPE_STRING;
                b.buffer = const_cast<char*>(strHold.back().data());
                lengths[i] = static_cast<unsigned long>(strHold.back().size());
                b.length = &lengths[i];
            }
        }, params[i]);
    }

    // 关键修复：一次性绑定完整数组（demo 中循环内逐个 bind_param 会互相覆盖）
    if (n > 0 && mysql_stmt_bind_param(stmt, binds.data()) != 0) {
        throw std::runtime_error(std::string("mysql_stmt_bind_param 失败: ") + mysql_stmt_error(stmt));
    }
}

// ============================ 内部公共实现 ============================

namespace {

/// 打开预处理语句并完成参数绑定
struct StmtGuard {
    MYSQL_STMT* stmt;
    explicit StmtGuard(MYSQL* conn, const std::string& sql) {
        stmt = mysql_stmt_init(conn);
        if (!stmt) throw std::runtime_error("mysql_stmt_init 失败");
        if (mysql_stmt_prepare(stmt, sql.c_str(), sql.length()) != 0) {
            std::string err = mysql_stmt_error(stmt);
            mysql_stmt_close(stmt);
            throw std::runtime_error("SQL 预处理失败: " + err + " | sql=" + sql);
        }
    }
    ~StmtGuard() { if (stmt) mysql_stmt_close(stmt); }
    StmtGuard(const StmtGuard&) = delete;
    StmtGuard& operator=(const StmtGuard&) = delete;
};

/// 输出缓冲区上限：对齐歌词/长文本场景（1MB 封顶，超出截断并告警）
constexpr unsigned long kMaxFieldBuf = 1u << 20;

/// 执行查询并把结果集转为 Json 数组（行 = {列名: 值}）
Json::Value fetchAll(MYSQL_STMT* stmt) {
    Json::Value rows(Json::arrayValue);

    MYSQL_RES* meta = mysql_stmt_result_metadata(stmt);
    if (!meta) return rows; // 非 SELECT 语句无元数据

    const int n = mysql_num_fields(meta);

    // 关键修复：按「列定义长度」分配输出缓冲区（demo 用的 max_length 未 store_result 时恒为 0）
    std::vector<MYSQL_BIND> binds(n);
    std::vector<std::vector<char>> bufs(n);
    std::vector<unsigned long> lens(n, 0);
    std::vector<char> isNull(n, 0);
    std::vector<unsigned long> defLen(n, 0);

    for (int i = 0; i < n; ++i) {
        MYSQL_FIELD* f = mysql_fetch_field_direct(meta, i);
        defLen[i] = f->length > 0 ? f->length : 64;
        unsigned long cap = defLen[i] < kMaxFieldBuf ? defLen[i] : kMaxFieldBuf;
        bufs[i].assign(cap + 1, 0);

        std::memset(&binds[i], 0, sizeof(MYSQL_BIND));
        binds[i].buffer_type = f->type;
        binds[i].buffer = bufs[i].data();
        binds[i].buffer_length = cap;
        binds[i].length = &lens[i];
        binds[i].is_null = &isNull[i];
    }

    if (mysql_stmt_bind_result(stmt, binds.data()) != 0) {
        mysql_free_result(meta);
        throw std::runtime_error(std::string("mysql_stmt_bind_result 失败: ") + mysql_stmt_error(stmt));
    }

    while (true) {
        int rc = mysql_stmt_fetch(stmt);
        if (rc == MYSQL_NO_DATA) break;          // 正常取完
        if (rc == 1) {                            // 真实错误
            mysql_free_result(meta);
            throw std::runtime_error(std::string("mysql_stmt_fetch 失败: ") + mysql_stmt_error(stmt));
        }
        // rc == MYSQL_DATA_TRUNCATED：字段超缓冲区，按实际长度截取（下方统一封顶处理）
        Json::Value row(Json::objectValue);
        for (int i = 0; i < n; ++i) {
            MYSQL_FIELD* f = mysql_fetch_field_direct(meta, i);
            if (isNull[i]) {
                row[f->name] = Json::nullValue;
                continue;
            }
            if (lens[i] > kMaxFieldBuf) {
                LOG_WARN << "[db] 字段 " << f->name << " 长度 " << lens[i] << " 超上限已截断";
                lens[i] = kMaxFieldBuf;
            }
            // 数值类型还原为 JSON number，其余按字符串
            switch (f->type) {
                case MYSQL_TYPE_TINY:
                case MYSQL_TYPE_SHORT:
                case MYSQL_TYPE_LONG:
                case MYSQL_TYPE_LONGLONG:
                case MYSQL_TYPE_INT24:
                    row[f->name] = static_cast<Json::Int64>(std::strtoll(bufs[i].data(), nullptr, 10));
                    break;
                case MYSQL_TYPE_FLOAT:
                case MYSQL_TYPE_DOUBLE:
                case MYSQL_TYPE_DECIMAL:
                case MYSQL_TYPE_NEWDECIMAL:
                    row[f->name] = std::strtod(bufs[i].data(), nullptr);
                    break;
                default:
                    row[f->name] = std::string(bufs[i].data(), lens[i]);
            }
        }
        rows.append(std::move(row));
    }

    mysql_free_result(meta);
    return rows;
}

} // namespace

// ============================ DBUtil ============================

Json::Value DBUtil::query(const std::string& sql, const DbParams& params) {
    auto conn = ConnectionPool::instance().acquire();
    if (!conn) throw err::serverError("数据库连接池获取超时");
    return Stmt::query(conn.get(), sql, params);
}

std::int64_t DBUtil::execute(const std::string& sql, const DbParams& params) {
    auto conn = ConnectionPool::instance().acquire();
    if (!conn) throw err::serverError("数据库连接池获取超时");
    return Stmt::execute(conn.get(), sql, params);
}

Json::Value DBUtil::queryOne(const std::string& sql, const DbParams& params) {
    Json::Value rows = query(sql, params);
    return rows.empty() ? Json::nullValue : rows[0];
}

// ============================ Stmt（事务内复用同一连接） ============================

Json::Value DBUtil::Stmt::query(MYSQL* conn, const std::string& sql, const DbParams& params) {
    StmtGuard g(conn, sql);
    Binder b;
    b.bind(g.stmt, params);
    if (mysql_stmt_execute(g.stmt) != 0) {
        throw std::runtime_error(std::string("SQL 执行失败: ") + mysql_stmt_error(g.stmt) + " | sql=" + sql);
    }
    return fetchAll(g.stmt);
}

std::int64_t DBUtil::Stmt::execute(MYSQL* conn, const std::string& sql, const DbParams& params) {
    StmtGuard g(conn, sql);
    Binder b;
    b.bind(g.stmt, params);
    if (mysql_stmt_execute(g.stmt) != 0) {
        throw std::runtime_error(std::string("SQL 执行失败: ") + mysql_stmt_error(g.stmt) + " | sql=" + sql);
    }
    return static_cast<std::int64_t>(mysql_stmt_affected_rows(g.stmt));
}

// ============================ Transaction ============================

Transaction::Transaction() {
    conn_ = ConnectionPool::instance().acquire();
    if (!conn_) return; // active_ 保持 false，析构安全
    active_ = mysql_autocommit(conn_.get(), 0) == 0;
}

Transaction::~Transaction() {
    if (active_ && conn_) mysql_rollback(conn_.get());
    // conn_（shared_ptr）析构时连接自动归还池
}

bool Transaction::commit() noexcept {
    if (!active_ || !conn_) return false;
    active_ = false;
    return mysql_commit(conn_.get()) == 0;
}

void Transaction::rollback() noexcept {
    if (!active_ || !conn_) return;
    active_ = false;
    mysql_rollback(conn_.get());
}

} // namespace sonic
