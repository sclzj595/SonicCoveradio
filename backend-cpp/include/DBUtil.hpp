#pragma once
/**
 * DB 访问层 —— 基于 demo 版 DBUtil 重写：
 *  1. 全部走预处理语句（demo 中 LIMIT 字符串拼接的注入面已消除）
 *  2. 修复 demo 的悬垂指针 UB：绑定值统一存入持有容器，mysql_stmt_bind_param 仅调用一次
 *  3. 修复输出缓冲区按 max_length 分配导致的堆溢出：按列定义长度分配并封顶
 *  4. 错误一律上抛异常，不再静默返回空 JSON
 */
#include <variant>
#include <vector>
#include <string>
#include <json/json.h>
#include "Transaction.hpp"

typedef struct st_mysql_stmt MYSQL_STMT;

namespace sonic {

using DbParam = std::variant<std::monostate, std::int64_t, double, std::string>;
using DbParams = std::vector<DbParam>;

class DBUtil {
public:
    /// 查询，返回行数组（每行为 {列名: 值}，NULL -> JSON null）
    /// 失败抛 std::runtime_error
    static Json::Value query(const std::string& sql, const DbParams& params = {});

    /// 执行 INSERT/UPDATE/DELETE，返回受影响行数
    static std::int64_t execute(const std::string& sql, const DbParams& params = {});

    /// 查询单行；无结果返回 nullValue
    static Json::Value queryOne(const std::string& sql, const DbParams& params = {});

    // ---------- 事务内使用的 prepared 执行器 ----------
    class Stmt {
    public:
        /// tx 内执行查询/执行语句（自动完成参数绑定与结果集转换）
        static Json::Value query(MYSQL* conn, const std::string& sql, const DbParams& params);
        static std::int64_t execute(MYSQL* conn, const std::string& sql, const DbParams& params);
    };

    // 禁止实例化
    DBUtil() = delete;
};

/// 参数绑定实现（声明在头文件内联区，供 Stmt 与内部复用）
struct Binder {
    std::vector<MYSQL_BIND> binds;
    std::vector<unsigned long> lengths;
    std::vector<char> isNulls;
    // 值持有区：string 的 data()、数值的地址都在这里，出函数不会悬垂
    std::vector<std::string> strHold;
    std::vector<std::int64_t> intHold;
    std::vector<double> dblHold;

    void bind(MYSQL_STMT* stmt, const DbParams& params);
};

} // namespace sonic
