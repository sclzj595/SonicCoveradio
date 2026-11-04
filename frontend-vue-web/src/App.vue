<script setup>
import { onMounted } from 'vue'
import { useThemeStore } from '@/store/theme'
import { NConfigProvider, darkTheme, lightTheme } from 'naive-ui'
import AppHeader from '@/components/AppHeader.vue'
import PlayerBar from '@/components/PlayerBar.vue'
import FooterBar from '@/components/FooterBar.vue'
import Toast from '@/components/Toast.vue'
import SyncResumePrompt from '@/components/SyncResumePrompt.vue'
import { useAnalytics } from '@/composables/useAnalytics'

const theme = useThemeStore()
const analytics = useAnalytics()
onMounted(() => { analytics.start() })

function getNaiveTheme() {
  return theme.theme === 'dark' ? darkTheme : lightTheme
}
</script>

<template>
  <NConfigProvider :theme="getNaiveTheme()">
    <div class="app-shell">
      <Toast />
      <SyncResumePrompt />
      <AppHeader />
      <main class="app-main">
        <router-view v-slot="{ Component, route }">
          <transition name="fade" mode="out-in">
            <component :is="Component" :key="route.path" />
          </transition>
        </router-view>
      </main>
      <FooterBar />
      <PlayerBar />
    </div>
  </NConfigProvider>
</template>

<style lang="scss">
.app-shell {
  display: flex;
  flex-direction: column;
  min-height: 100vh;
  background: var(--bg);
  position: relative;
  // 页面上方的氛围光
  &::before {
    content: '';
    position: fixed;
    inset: 0;
    background: var(--aura-1), var(--aura-2);
    pointer-events: none;
    z-index: 0;
    opacity: 0.6;
  }
}

.app-main {
  flex: 1;
  position: relative;
  z-index: 1;
  padding-top: 64px;
  padding-bottom: 88px;
  // 滚动条美化
  scrollbar-width: thin;
  scrollbar-color: var(--surface-border) transparent;
  &::-webkit-scrollbar { width: 8px; }
  &::-webkit-scrollbar-thumb {
    background: var(--surface-border);
    border-radius: 4px;
    &:hover { background: var(--text-dim); }
  }
  &::-webkit-scrollbar-track { background: transparent; }

  // 响应式：小屏减小内边距
  @media (max-width: 768px) {
    padding-top: 56px;
    padding-bottom: 72px;
  }
}

// 页面切换动效
.fade-enter-active,
.fade-leave-active {
  transition: opacity 0.22s ease, transform 0.22s ease;
}
.fade-enter-from {
  opacity: 0;
  transform: translateY(10px);
}
.fade-leave-to {
  opacity: 0;
  transform: translateY(-6px);
}
</style>