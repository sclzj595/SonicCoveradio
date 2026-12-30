/**
 * sonic-native —— SonicCoveradio 纯 C++ 后端（可插拔双后端的 native 侧）
 *
 * 启动流程：加载配置 → 初始化连接池 → 注册路由/过滤器 → 全局异常兜底 → 启动事件循环
 *
 * 运行目录约定：以 backend-cpp/ 为工作目录（conf/、logs/ 相对路径）
 */
#include <drogon/drogon.h>
#include <json/json.h>
#include <fstream>
#include <cstdlib>

#include "ConnectionPool.hpp"
#include "Result.hpp"
#include "BizError.hpp"
#include "HealthController.hpp"

using namespace drogon;

namespace {

/// 读取 conf/db.json 初始化连接池（字段对齐 Spring application.yml 的 hikari + datasource）
void initDbPool() {
    std::ifstream f("conf/db.json");
    if (!f) throw std::runtime_error("conf/db.json 不存在（请以 backend-cpp/ 为工作目录启动）");

    Json::Value cfg;
    Json::CharReaderBuilder b;
    std::string errs;
    if (!Json::parseFromStream(b, f, &cfg, &errs)) {
        throw std::runtime_error("conf/db.json 解析失败: " + errs);
    }

    sonic::ConnectionPool::Options opts;
    opts.host = cfg.get("host", "127.0.0.1").asString();
    opts.port = static_cast<unsigned int>(cfg.get("port", 3306).asUInt());
    opts.user = cfg["user"].asString();
    opts.password = cfg["password"].asString();
    opts.database = cfg["database"].asString();
    opts.minConn = cfg["pool"].get("min_conn", 5).asInt();
    opts.maxConn = cfg["pool"].get("max_conn", 20).asInt();
    opts.acquireTimeoutMs = cfg["pool"].get("acquire_timeout_ms", 3000).asInt();
    opts.connectTimeoutS = cfg["pool"].get("connect_timeout_s", 10).asInt();

    sonic::ConnectionPool::instance().init(opts);
}

} // namespace

int main(int argc, char* argv[]) {
    // 配置文件路径可被第一个命令行参数覆盖（便于 dev/prod 切换）
    const char* appConf = argc > 1 ? argv[1] : "conf/app.json";

    try {
        initDbPool();
    } catch (const std::exception& e) {
        LOG_FATAL << "数据库连接池初始化失败: " << e.what();
        return 1;
    }

    app().loadConfigFile(appConf);

    // ---------- 全局异常兜底：对齐 Spring GlobalExceptionHandler ----------
    // Controller/service 抛 sonic::BizError -> Result::fail(code,msg)；其他异常 -> 500
    app().setExceptionHandler([](const std::exception& e, const HttpRequestPtr&) {
        if (auto* biz = dynamic_cast<const sonic::BizError*>(&e)) {
            return sonic::Result::toResponse(sonic::Result::fail(biz->code(), biz->what()));
        }
        LOG_ERROR << "未捕获异常: " << e.what();
        return sonic::Result::toResponse(sonic::Result::fail(500, "服务器内部错误"));
    });

    // ---------- 404 兜底：统一 Result 格式（对齐 Spring 的 404 语义） ----------
    app().setCustom404Handler([](const HttpRequestPtr& req,
                                 std::function<void(const HttpResponsePtr&)>&& cb) {
        cb(sonic::Result::toResponse(sonic::Result::fail(404, "接口不存在: " + req->path())));
    });

    // ---------- 业务 Controller 注册点 ----------
    // P2 起按域追加：MusicController / SearchController / PlaylistController ...
    // 注册方式与 HealthController 一致，路由前缀统一 /api（对齐 Spring context-path）
    // 监听地址/端口统一由 conf/app.json 的 listeners 管理（对齐 Spring application.yml 的 server 段）

    LOG_INFO << "sonic-native 启动: http://0.0.0.0:9100/api/healthz";
    app().run();
    return 0;
}
