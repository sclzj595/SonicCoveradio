#include "HealthController.hpp"
#include "Result.hpp"
#include "ConnectionPool.hpp"
#include <json/json.h>

namespace sonic {

void HealthController::health(const drogon::HttpRequestPtr&,
                              std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
    auto st = ConnectionPool::instance().stats();

    Json::Value data;
    data["status"] = "UP";
    data["service"] = "sonic-native";
    Json::Value pool;
    pool["total"] = st.total;
    pool["idle"] = st.idle;
    data["db_pool"] = pool;

    callback(Result::toResponse(Result::ok(std::move(data))));
}

} // namespace sonic
