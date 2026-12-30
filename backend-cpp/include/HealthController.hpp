#pragma once
/**
 * 健康检查 —— 对齐 Spring Actuator /api/healthz
 * 暴露连接池状态，供 Nginx upstream 探活与 Spring HealthIndicator 双后端互探
 */
#include <drogon/drogon.h>

namespace sonic {

class HealthController : public drogon::HttpController<HealthController> {
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(HealthController::health, "/api/healthz", drogon::Get);
    METHOD_LIST_END

    void health(const drogon::HttpRequestPtr& req,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

} // namespace sonic
