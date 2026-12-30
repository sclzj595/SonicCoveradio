#pragma once
/**
 * 业务异常 —— 对齐 Spring 端 BizException + GlobalExceptionHandler
 * service 层抛出，main.cpp 的全局异常处理器统一转 Result::fail
 */
#include <stdexcept>
#include <string>

namespace sonic {

class BizError : public std::runtime_error {
public:
    explicit BizError(int code, const std::string& msg)
        : std::runtime_error(msg), code_(code) {}

    int code() const noexcept { return code_; }

private:
    int code_;
};

/// 常用错误码（与 Spring Result 语义保持一致）
namespace err {
inline BizError unauthorized(const std::string& m = "未登录或凭证失效") { return {401, m}; }
inline BizError forbidden(const std::string& m = "无权限访问")          { return {403, m}; }
inline BizError notFound(const std::string& m = "资源不存在")          { return {404, m}; }
inline BizError badRequest(const std::string& m = "请求参数错误")      { return {400, m}; }
inline BizError serverError(const std::string& m = "服务器内部错误")   { return {500, m}; }
} // namespace err

} // namespace sonic
