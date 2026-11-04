import { defineStore } from 'pinia'
import { ref, watch } from 'vue'

const KEY = 'soniccoveradio-theme'

export type ThemeMode = 'dark' | 'light'

export const useThemeStore = defineStore('theme', () => {
  const saved = localStorage.getItem(KEY) as ThemeMode || 'dark'
  const theme = ref<ThemeMode>(saved)
  document.documentElement.setAttribute('data-theme', saved)

  function toggle(): void {
    theme.value = theme.value === 'dark' ? 'light' : 'dark'
  }

  watch(theme, (val) => {
    document.documentElement.setAttribute('data-theme', val)
    localStorage.setItem(KEY, val)
  })

  return { theme, toggle }
})