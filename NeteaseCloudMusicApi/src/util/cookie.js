// ============================================================
// Cookie 工具（复用 Mineradio 逻辑，多用户适配）
//   - normalizeCookieHeader：把 set-cookie 数组 / 对象 / 字符串统一成 "k=v; k=v"
//   - parseCookieString：把 cookie 字符串解析成 {k: v}
//   - maskCookie：日志脱敏
// ============================================================

const COOKIE_ATTRIBUTE_NAMES = new Set([
  'path', 'domain', 'expires', 'max-age', 'samesite', 'secure', 'httponly',
]);

function collectCookiePair(picked, key, value) {
  key = String(key || '').trim();
  if (!key || COOKIE_ATTRIBUTE_NAMES.has(key.toLowerCase())) return;
  if (value === null || value === undefined) return;
  picked.set(key, String(value).trim());
}

function collectCookieInput(input, picked) {
  if (input === null || input === undefined) return;
  if (Array.isArray(input)) {
    input.forEach((item) => collectCookieInput(item, picked));
    return;
  }
  if (typeof input === 'object') {
    if (input.name && Object.prototype.hasOwnProperty.call(input, 'value')) {
      collectCookiePair(picked, input.name, input.value);
      return;
    }
    Object.keys(input).forEach((key) => {
      const value = input[key];
      if (value && typeof value === 'object' && Object.prototype.hasOwnProperty.call(value, 'value')) {
        collectCookiePair(picked, key, value.value);
      } else if (typeof value !== 'object') {
        collectCookiePair(picked, key, value);
      }
    });
    return;
  }
  if (typeof input === 'string') {
    input.split(';').forEach((pair) => {
      const idx = pair.indexOf('=');
      if (idx > 0) collectCookiePair(picked, pair.slice(0, idx), pair.slice(idx + 1));
    });
  }
}

function normalizeCookieHeader(input) {
  if (!input) return '';
  const picked = new Map();
  collectCookieInput(input, picked);
  return Array.from(picked, ([k, v]) => `${k}=${v}`).join('; ').trim();
}

function parseCookieString(input) {
  const picked = new Map();
  collectCookieInput(input, picked);
  const obj = {};
  picked.forEach((v, k) => { obj[k] = v; });
  return obj;
}

/**
 * 日志脱敏：保留 MUSIC_U=***，其余正常显示
 */
function maskCookie(cookie) {
  if (!cookie || typeof cookie !== 'string') return '';
  return cookie
    .replace(/(MUSIC_U=)[^;]+/gi, '$1***')
    .replace(/(NMTID=)[^;]+/i, '$1***');
}

/**
 * 校验 cookie 是否包含有效登录凭证 MUSIC_U
 */
function isValidNeteaseCookie(cookie) {
  if (!cookie || typeof cookie !== 'string') return false;
  const obj = parseCookieString(cookie);
  return !!obj.MUSIC_U;
}

/**
 * 从 NeteaseCloudMusicApi 的响应里提取 cookie
 *   响应可能放在 resp.cookie / resp.body.cookie / resp.body.data.cookie
 */
function readCookieFromResponse(resp) {
  const candidates = [
    resp && resp.cookie,
    resp && resp.body && resp.body.cookie,
    resp && resp.body && resp.body.data && resp.body.data.cookie,
    resp && resp.body && resp.body.data && resp.body.data.cookies,
  ];
  for (const c of candidates) {
    const cookie = normalizeCookieHeader(c);
    if (cookie) return cookie;
  }
  return '';
}

module.exports = {
  normalizeCookieHeader,
  parseCookieString,
  maskCookie,
  isValidNeteaseCookie,
  readCookieFromResponse,
};
