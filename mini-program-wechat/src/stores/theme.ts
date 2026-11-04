import { reactive } from "vue";

export type ThemeMode = "dark" | "light" | "auto";

interface ThemeState {
  mode: ThemeMode;
  primaryColor: string;
  accentColor: string;
}

const state = reactive<ThemeState>({
  mode: "dark",
  primaryColor: "#818cf8",
  accentColor: "#f5f5f7",
});

export const themeStore = {
  state,

  setMode(mode: ThemeMode) {
    state.mode = mode;
    uni.setStorageSync("themeMode", mode);
  },

  setColors(primary: string, accent: string) {
    state.primaryColor = primary;
    state.accentColor = accent;
    uni.setStorageSync("primaryColor", primary);
    uni.setStorageSync("accentColor", accent);
  },

  init() {
    const savedMode = uni.getStorageSync("themeMode") as ThemeMode | undefined;
    if (savedMode) {
      state.mode = savedMode;
    }
    const savedPrimary = uni.getStorageSync("primaryColor");
    if (savedPrimary) {
      state.primaryColor = savedPrimary;
    }
    const savedAccent = uni.getStorageSync("accentColor");
    if (savedAccent) {
      state.accentColor = savedAccent;
    }
  },
};
