#pragma once
/**
 * 统一返回体 —— 与 Spring 端 core/common/result/Result.java 逐字段对齐
 *
 * {
 *   "code": 200,
 *   "msg": "success",
 *   "data": {...},          // data 为 null 时整个字段省略（对齐 @JsonInclude(NON_NULL)）
 *   "timestamp": 1788666666 // 秒级，对齐 System.currentTimeMillis()/1000
 * }
 */
#include <json/json.h>
#include <drogon/drogon.h>
#include <ctime>

namespace sonic {

struct Result {
    int code = 200;
    std::string msg = "success";
    Json::Value data = Json::nullValue;
    long long timestamp = ::time(nullptr);

    Json::Value toJson() const {
        Json::Value j;
        j["code"] = code;
        j["msg"] = msg;
        // 对齐 NON_NULL：null data 不输出
        if (!data.isNull()) j["data"] = data;
        j["timestamp"] = static_cast<Json::Int64>(timestamp);
        return j;
    }

    static Result ok(Json::Value data = Json::nullValue, std::string m = "success") {
        Result r;
        r.data = std::move(data);
        r.msg = std::move(m);
        return r;
    }

    static Result fail(int c, std::string m, Json::Value d = Json::nullValue) {
        Result r;
        r.code = c;
        r.msg = std::move(m);
        r.data = std::move(d);
        return r;
    }

    bool isSuccess() const { return code == 200; }
};

/// Result -> HTTP 响应（业务码 200 对应 HTTP 200，其余对齐 Spring 的 HTTP 状态语义）
inline drogon::HttpResponsePtr toResponse(const Result& r) {
    auto resp = drogon::HttpResponse::newHttpJsonResponse(r.toJson());
    resp->setStatusCode(r.isSuccess() ? drogon::k200OK
                        : r.code == 401 ? drogon::k401Unauthorized
                        : r.code == 403 ? drogon::k403Forbidden
                        : r.code == 404 ? drogon::k404NotFound
                        : drogon::k500InternalServerError);
    return resp;
}

} // namespace sonic
