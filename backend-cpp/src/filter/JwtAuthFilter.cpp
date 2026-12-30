#include "JwtAuthFilter.hpp"
#include "Result.hpp"
#include <json/json.h>
#include <string>
#include <vector>

namespace sonic {

namespace {

/// base64url 解码（JWT payload 段），P1 骨架用；接 jwt-cpp 后移除
bool base64UrlDecode(const std::string& in, std::string& out) {
    static const std::string b64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
    out.clear();
    int val = 0, valb = -8;
    for (char c : in) {
        if (c == '=') break;
        auto p = b64.find(c);
        if (p == std::string::npos) return false;
        val = (val << 6) + static_cast<int>(p);
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<char>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return true;
}

} // namespace

void JwtAuthFilter::doFilter(const drogon::HttpRequestPtr& req,
                             drogon::FilterCallback&& chainEnd,
                             drogon::FilterChainCallback&& next) {
    const auto& path = req->path();

    // ---- Terminal-Type 校验（对齐 Spring vibemusic.terminal.allowed） ----
    static const std::vector<std::string> allowed = {"web", "qt", "mini"};
    std::string terminal(req->getHeader("Terminal-Type"));
    bool terminalOk = false;
    for (const auto& t : allowed) {
        if (terminal == t) { terminalOk = true; break; }
    }
    if (!terminalOk) {
        chainEnd(Result::toResponse(Result::fail(400, "缺少或非法的 Terminal-Type 头")));
        return;
    }

    // ---- Bearer token 提取 ----
    std::string auth(req->getHeader("Authorization"));
    const std::string prefix = "Bearer ";
    if (auth.rfind(prefix, 0) != 0 || auth.size() <= prefix.size()) {
        chainEnd(Result::toResponse(Result::fail(401, "未登录或凭证失效")));
        return;
    }
    std::string token = auth.substr(prefix.size());

    // ---- P1 骨架级校验：解 payload 取 exp/userId ----
    // TODO(P1): 接入 jwt-cpp 做 HS256 验签（密钥 = env JWT_SECRET，与 Spring 共享）。
    //           此处仅做 payload 可解码 + 过期检查，防裸奔，不防伪造。
    auto dot1 = token.find('.');
    auto dot2 = token.find('.', dot1 == std::string::npos ? 0 : dot1 + 1);
    if (dot1 == std::string::npos || dot2 == std::string::npos) {
        chainEnd(Result::toResponse(Result::fail(401, "凭证格式错误")));
        return;
    }
    std::string payload;
    if (!base64UrlDecode(token.substr(dot1 + 1, dot2 - dot1 - 1), payload)) {
        chainEnd(Result::toResponse(Result::fail(401, "凭证格式错误")));
        return;
    }

    Json::Value claims;
    Json::CharReaderBuilder b;
    std::string errs;
    std::istringstream ss(payload);
    if (!Json::parseFromStream(b, ss, &claims, &errs)
        || !claims.isMember("exp") || !claims.isMember("userId")) {
        chainEnd(Result::toResponse(Result::fail(401, "凭证解析失败")));
        return;
    }

    long long exp = claims["exp"].asInt64();
    if (::time(nullptr) >= exp) {
        chainEnd(Result::toResponse(Result::fail(401, "登录已过期，请重新登录")));
        return;
    }

    // 透传给 Controller 层（对齐 Spring UserContext）
    req->attributes()->insert("userId", claims["userId"]);
    req->attributes()->insert("terminal", terminal);

    next();
}

} // namespace sonic
