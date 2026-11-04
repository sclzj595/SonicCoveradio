// ============================================================
// 统一返回格式（对齐需求 8.2）
//   {
//     "code": 200,
//     "msg": "success",
//     "data": {},
//     "timestamp": 1788666666
//   }
// ============================================================

/**
 * 成功返回
 * @param {object} data
 * @param {string} msg
 */
function ok(data = null, msg = 'success') {
  return {
    code: 200,
    msg,
    data,
    timestamp: Math.floor(Date.now() / 1000),
  };
}

/**
 * 失败返回
 * @param {number} code 业务错误码（非 200）
 * @param {string} msg
 * @param {object} extra 额外字段，会合并到 data
 */
function fail(code, msg, extra = null) {
  return {
    code,
    msg,
    data: extra,
    timestamp: Math.floor(Date.now() / 1000),
  };
}

// ---------- 标准错误码 ----------
const CODE = {
  // 通用
  OK: 200,
  BAD_REQUEST: 400,
  UNAUTHORIZED: 401,
  FORBIDDEN: 403,
  NOT_FOUND: 404,
  RATE_LIMITED: 429,
  INTERNAL_ERROR: 500,
  // 网易云业务
  NETEASE_COOKIE_MISSING: 4001,
  NETEASE_COOKIE_EXPIRED: 4002,
  NETEASE_QR_EXPIRED: 4003,
  NETEASE_QR_INVALID: 4004,
  NETEASE_API_ERROR: 4005,
  NETEASE_RESTRICTED: 4006, // 版权 / VIP 限制
  NETEASE_USER_NOT_BOUND: 4007,
};

module.exports = {
  ok,
  fail,
  CODE,
};
