<script setup>
import { computed } from 'vue'
import { useThemeStore } from '@/store/theme'
import { useAuthStore } from '@/store/auth'
import { useRouter } from 'vue-router'
import { Sun, Moon, Heart, Settings } from 'lucide-vue-next'

const theme = useThemeStore()
const auth = useAuthStore()
const router = useRouter()

const brandIcon = computed(() => theme.theme === 'light' ? '/favicon-light.png' : '/favicon.png')

function handleLogout() {
  auth.logout()
  router.push('/login')
}

const navItems = [
  { path: '/', label: '首页' },
  { path: '/search', label: '搜索' },
  { path: '/playlists', label: '歌单' },
  { path: '/likes', label: '我喜欢' },
  { path: '/history', label: '历史' }
]
</script>

<template>
  <header class="app-header frosted-card">
    <div class="header-inner">
      <router-link to="/" class="brand">
        <img :src="brandIcon" alt="" class="brand-icon" />
        <span class="gradient-text brand-text">SonicCoveradio</span>
      </router-link>

      <!-- 导航 -->
      <nav class="nav" v-if="auth.isLoggedIn">
        <router-link v-for="item in navItems" :key="item.path" :to="item.path" class="nav-link" active-class="nav-active">
          {{ item.label }}
        </router-link>
      </nav>

      <div style="flex:1" />

      <button class="icon-btn" @click="theme.toggle" :title="theme.theme === 'dark' ? '切换亮色' : '切换暗色'">
        <Sun v-if="theme.theme === 'dark'" :size="20" />
        <Moon v-else :size="20" />
      </button>

      <template v-if="auth.isLoggedIn">
        <router-link to="/settings" class="icon-btn" title="设置">
          <Settings :size="20" />
        </router-link>
        <router-link to="/login?tab=netease" class="bind-netease-btn" title="绑定网易云账号">
          <Heart :size="16" />
          <span>绑定网易云</span>
        </router-link>
        <span class="user-name">{{ auth.user?.nickname || auth.user?.username }}</span>
        <button class="logout-btn" @click="handleLogout">退出</button>
      </template>
    </div>
  </header>
</template>

<style lang="scss" scoped>
.app-header {
  border-radius: 0;
  border-top: none;
  border-left: none;
  border-right: none;
  position: fixed;
  top: 0;
  left: 0;
  right: 0;
  z-index: 100;
  height: 64px;
  display: flex;
  align-items: center;
  background: var(--surface-strong);
  border-bottom: 1px solid var(--surface-border);
  backdrop-filter: blur(18px);
  -webkit-backdrop-filter: blur(18px);

  .header-inner {
    width: 100%;
    max-width: 1200px;
    margin: 0 auto;
    display: flex;
    align-items: center;
    padding: 0 clamp(32px, 10vw, 120px);
    gap: var(--space-xl);
  }

  @media (max-width: 768px) {
    height: 56px;
    .header-inner {
      padding: 0 16px;
      gap: var(--space-md);
    }
  }
}

.brand {
  display: flex;
  align-items: center;
  gap: 4px;
  flex-shrink: 0;
  text-decoration: none;
}

.brand-icon {
  width: 28px;
  height: 28px;
  border-radius: 6px;
  object-fit: contain;
}

.brand-text {
  font-family: var(--font-brand);
  font-size: 20px;
  font-weight: 700;
  letter-spacing: -0.5px;

  @media (max-width: 768px) {
    font-size: 17px;
  }
}

.nav {
  display: flex;
  gap: 2px;
  margin-left: var(--space-lg);

  @media (max-width: 640px) {
    margin-left: 12px;
    gap: 0;
  }
}

.nav-link {
  padding: 6px 14px;
  border-radius: var(--radius-md);
  font-size: 13px;
  color: var(--color-text-muted);
  text-decoration: none;
  transition: background 0.16s ease, color 0.16s ease;
  white-space: nowrap;
  &:hover { background: var(--color-surface-hover); color: var(--color-text-primary); }

  @media (max-width: 640px) {
    padding: 6px 8px;
    font-size: 12px;
  }
}

.nav-active { color: var(--color-primary); font-weight: 600; }

.icon-btn {
  width: 40px;
  height: 40px;
  display: flex;
  align-items: center;
  justify-content: center;
  border-radius: var(--radius-md);
  color: var(--color-text-secondary);
  border: none;
  background: none;
  cursor: pointer;
  transition: background 0.16s ease, color 0.16s ease;
  flex-shrink: 0;
  &:hover { background: var(--color-surface-hover); color: var(--color-text-primary); }
}

.user-name {
  margin-left: var(--space-sm);
  font-size: 13px;
  color: var(--color-text-secondary);
  white-space: nowrap;

  @media (max-width: 640px) {
    display: none;
  }
}

.bind-netease-btn {
  display: flex;
  align-items: center;
  gap: 4px;
  margin-left: var(--space-sm);
  font-size: 12px;
  color: var(--color-text-muted);
  padding: 4px 10px;
  border-radius: var(--radius-sm);
  text-decoration: none;
  transition: all 0.16s ease;
  white-space: nowrap;
  &:hover { color: var(--color-primary); background: var(--color-surface-hover); }

  @media (max-width: 640px) {
    span { display: none; }
    padding: 4px 6px;
  }
}

.logout-btn {
  margin-left: var(--space-sm);
  font-size: 12px;
  color: var(--color-text-muted);
  padding: 4px 10px;
  border-radius: var(--radius-sm);
  border: none;
  background: none;
  cursor: pointer;
  transition: color 0.16s ease;
  white-space: nowrap;
  &:hover { color: #f43f5e; }
}
</style>
