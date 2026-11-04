import { post, get } from "../utils/request";
import type { User } from "../types";

export interface LoginResult {
  user: User;
  accessToken: string;
  refreshToken: string;
}

export interface NeteaseLoginResult {
  user: User;
  accessToken: string;
  refreshToken: string;
}

export async function login(username: string, password: string): Promise<LoginResult> {
  return post<LoginResult>("/auth/login", { username, password });
}

export async function logout(): Promise<void> {
  return post<void>("/auth/logout");
}

export async function refreshToken(token: string): Promise<{ accessToken: string }> {
  return post<{ accessToken: string }>("/auth/refresh", { refreshToken: token });
}

export async function neteaseLogin(code: string): Promise<NeteaseLoginResult> {
  return post<NeteaseLoginResult>("/auth/netease/callback", { code });
}

export async function getProfile(): Promise<User> {
  return get<User>("/auth/profile");
}
