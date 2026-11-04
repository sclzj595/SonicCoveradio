import type { ApiResponse } from "../types";

// 根据小程序运行环境自动切换：develop/trial 用本地后端，release 用已备案 https 域名
function resolveBaseUrl(): string {
  try {
    const info = uni.getAccountInfoSync();
    const env = info.miniProgram.envVersion;
    if (env === "release") {
      return "https://api.soniccoveradio.com"; // 生产环境（需已备案 + https）
    }
  } catch {}
  return "http://127.0.0.1:8081/api"; // 开发/体验环境（需在开发者工具勾选"不校验合法域名"）
}
const BASE_URL = resolveBaseUrl();
const MAX_RETRIES = 2;
const RETRY_DELAY_MS = 500;

interface RequestOptions {
  url: string;
  method?: "GET" | "POST" | "PUT" | "DELETE";
  data?: Record<string, unknown>;
  params?: Record<string, unknown>;
  headers?: Record<string, string>;
  retries?: number;
}

function buildQueryString(params?: Record<string, unknown>): string {
  if (!params) return "";
  const parts: string[] = [];
  for (const key in params) {
    if (params[key] !== undefined && params[key] !== null) {
      parts.push(`${encodeURIComponent(key)}=${encodeURIComponent(String(params[key]))}`);
    }
  }
  return parts.length > 0 ? `?${parts.join("&")}` : "";
}

function delay(ms: number): Promise<void> {
  return new Promise(resolve => setTimeout(resolve, ms));
}

async function executeRequest<T>(options: RequestOptions, attempt: number): Promise<T> {
  return new Promise((resolve, reject) => {
    const token = uni.getStorageSync("accessToken");
    const userId = uni.getStorageSync("userId");

    const header: Record<string, string> = {
      "Content-Type": "application/json",
      ...options.headers,
    };

    if (token) {
      header["Authorization"] = `Bearer ${token}`;
    }
    header["Terminal-Type"] = "mini";
    if (userId) {
      header["X-Platform-User-Id"] = String(userId);
    }

    const fullUrl = BASE_URL + options.url + buildQueryString(options.params);

    uni.request({
      url: fullUrl,
      method: options.method || "GET",
      data: options.data,
      header,
      success: (res) => {
        const result = res.data as ApiResponse<T>;
        if (result.code === 200) {
          resolve(result.data);
        } else {
          reject(new Error(result.msg || "请求失败"));
        }
      },
      fail: async (err) => {
        const maxRetries = options.retries ?? MAX_RETRIES;
        if (attempt < maxRetries) {
          await delay(RETRY_DELAY_MS * (attempt + 1));
          try {
            const result = await executeRequest<T>(options, attempt + 1);
            resolve(result);
          } catch (e) {
            reject(new Error(err.errMsg || "请求失败"));
          }
        } else {
          reject(new Error(err.errMsg || "请求失败"));
        }
      },
    });
  });
}

export function request<T>(options: RequestOptions): Promise<T> {
  return executeRequest<T>(options, 0);
}

export function get<T>(url: string, params?: Record<string, unknown>): Promise<T> {
  return request<T>({ url, method: "GET", params });
}

export function post<T>(url: string, data?: Record<string, unknown>): Promise<T> {
  return request<T>({ url, method: "POST", data });
}

export function put<T>(url: string, data?: Record<string, unknown>): Promise<T> {
  return request<T>({ url, method: "PUT", data });
}

export function del<T>(url: string): Promise<T> {
  return request<T>({ url, method: "DELETE" });
}
