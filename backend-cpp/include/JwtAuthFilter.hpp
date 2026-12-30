#pragma once
/**
 * JWT 鉴权过滤器 —— 对齐 Spring core/common/filter/JwtAuthFilter
 *
 * 职责：
 *  1. 校验 Authorization: Bearer <token>（P1 骨架先做格式与过期检查，签名验签接 jwt-cpp）
 *  2. 校验 Terminal-Type 头（对齐 vibemusic.terminal.allowed: web,qt,mini）
 *  3. 通过后把 userId / terminal 写入 request attribute，供 Controller 层取用
 *
 * 验签密钥与 Spring 共享（JWT_SECRET），split 模式下 C++ 永不签发、只验签。
 */
#include <drogon/drogon.h>

namespace sonic {

class JwtAuthFilter : public drogon::HttpFilter<JwtAuthFilter, false> {
public:
    void doFilter(const drogon::HttpRequestPtr& req,
                  drogon::FilterCallback&& chainEnd,
                  drogon::FilterChainCallback&& next) override;
};

} // namespace sonic
