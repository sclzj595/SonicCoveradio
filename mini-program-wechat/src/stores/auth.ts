import { reactive, computed } from "vue";
import type { User } from "../types";

interface AuthState {
  isLoggedIn: boolean;
  user: User | null;
  token: string;
  refreshToken: string;
  neteaseCookie: string;
}

const state = reactive<AuthState>({
  isLoggedIn: false,
  user: null,
  token: "",
  refreshToken: "",
  neteaseCookie: "",
});

export const authStore = {
  state,
  userInfo: computed(() => state.user),
  isNeteaseLinked: computed(() => !!state.neteaseCookie),

  setLoggedIn(loggedIn: boolean) {
    state.isLoggedIn = loggedIn;
  },

  setUser(user: User) {
    state.user = user;
  },

  setToken(token: string) {
    state.token = token;
    if (token) {
      uni.setStorageSync("accessToken", token);
    } else {
      uni.removeStorageSync("accessToken");
    }
  },

  setRefreshToken(refreshToken: string) {
    state.refreshToken = refreshToken;
    if (refreshToken) {
      uni.setStorageSync("refreshToken", refreshToken);
    } else {
      uni.removeStorageSync("refreshToken");
    }
  },

  setNeteaseCookie(cookie: string) {
    state.neteaseCookie = cookie;
    if (cookie) {
      uni.setStorageSync("neteaseCookie", cookie);
    } else {
      uni.removeStorageSync("neteaseCookie");
    }
  },

  setUserInfo(user: User) {
    state.user = user;
    if (user) {
      uni.setStorageSync("userId", user.id);
      uni.setStorageSync("userInfo", JSON.stringify(user));
    } else {
      uni.removeStorageSync("userId");
      uni.removeStorageSync("userInfo");
    }
  },

  async loginSuccess(user: User, token: string, refreshToken?: string) {
    this.setLoggedIn(true);
    this.setUser(user);
    this.setToken(token);
    if (refreshToken) {
      this.setRefreshToken(refreshToken);
    }
  },

  async logout() {
    state.isLoggedIn = false;
    state.user = null;
    state.token = "";
    state.refreshToken = "";
    state.neteaseCookie = "";
    uni.removeStorageSync("accessToken");
    uni.removeStorageSync("refreshToken");
    uni.removeStorageSync("userId");
    uni.removeStorageSync("userInfo");
    uni.removeStorageSync("neteaseCookie");
  },

  init() {
    const token = uni.getStorageSync("accessToken");
    const refreshToken = uni.getStorageSync("refreshToken");
    const userInfoStr = uni.getStorageSync("userInfo");
    const neteaseCookie = uni.getStorageSync("neteaseCookie");

    if (token) {
      state.token = token;
      state.isLoggedIn = true;
    }
    if (refreshToken) {
      state.refreshToken = refreshToken;
    }
    if (userInfoStr) {
      try {
        state.user = JSON.parse(userInfoStr);
      } catch (e) {
        console.error("Parse user info error:", e);
      }
    }
    if (neteaseCookie) {
      state.neteaseCookie = neteaseCookie;
    }
  },
};
