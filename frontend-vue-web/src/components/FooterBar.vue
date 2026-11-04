<script setup>
import { computed } from 'vue'
import { useThemeStore } from '@/store/theme'

const theme = useThemeStore()
const iconSrc = computed(() => theme.theme === 'light' ? '/favicon-light.png' : '/favicon.png')
</script>

<template>
  <footer class="app-footer">
    <div class="footer-inner">
      <div class="footer-brand">
        <img :src="iconSrc" alt="" class="footer-icon" />
        <span class="footer-name gradient-text">SonicCoveradio</span>
      </div>
      <div class="footer-links">
        <a href="#" class="footer-link">关于我们</a>
        <a href="#" class="footer-link">反馈建议</a>
        <a href="https://github.com" target="_blank" class="footer-link">GitHub</a>
      </div>
      <div class="footer-info">
        <span>© 2026 SonicCoveradio · 个人音乐流媒体项目</span>
        <span class="footer-divider">|</span>
        <span>粤ICP备XXXXXXXX号-1</span>
      </div>
      <p class="footer-note">
        Powered by SpringBoot + Vue3 + Qt6 · 网易云音乐音源代理 · 仅供学习交流
      </p>
    </div>
  </footer>
</template>

<style lang="scss" scoped>
.app-footer {
  position: relative;
  z-index: 1;
  border-top: 1px solid var(--surface-border);
  background: var(--surface-weak);
  padding: 28px var(--space-lg) 24px;
  margin-top: auto;
  @media (max-width: 768px) {
    padding: 20px var(--space-sm) 18px;
  }
}

.footer-inner {
  max-width: 1100px;
  margin: 0 auto;
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 10px;
  text-align: center;
}

.footer-brand {
  display: flex;
  align-items: center;
  gap: 8px;
}

.footer-icon {
  width: 24px;
  height: 24px;
  border-radius: 5px;
}

.footer-name {
  font-family: var(--font-brand);
  font-size: 16px;
  font-weight: 700;
}

.footer-links {
  display: flex;
  gap: 20px;
}

.footer-link {
  font-size: 13px;
  color: var(--color-text-muted);
  text-decoration: none;
  transition: color 0.16s ease;
  &:hover { color: var(--color-primary); }
}

.footer-info {
  font-size: 12px;
  color: var(--color-text-muted);
  display: flex;
  gap: 8px;
  align-items: center;
}
.footer-divider { color: var(--surface-border); }

.footer-note {
  font-size: 11px;
  color: var(--color-text-muted);
  margin: 0;
  opacity: 0.65;
}
</style>
