<script setup>
import { ref, onMounted } from 'vue'
import { useSyncStore } from '@/store/sync'
import { usePlayerStore } from '@/store/player'
import { useToast } from '@/composables/useToast'
import { useAuthStore } from '@/store/auth'
import { useRouter } from 'vue-router'
import { RefreshCw, Smartphone, Monitor, Tablet, HelpCircle } from 'lucide-vue-next'

const sync = useSyncStore()
const player = usePlayerStore()
const toast = useToast()
const auth = useAuthStore()
const router = useRouter()

const syncing = ref(false)

onMounted(() => {
  sync.init()
  sync.fetchDevices()
})

function toggleSync() {
  sync.syncEnabled = !sync.syncEnabled
  if (sync.syncEnabled) {
    sync.start()
    toast.success('跨端同步已开启')
  } else {
    sync.stop()
    toast.info('跨端同步已关闭')
  }
}

async function doSyncNow() {
  if (syncing.value) return
  if (!player.current) {
    toast.info('当前没有正在播放的歌曲')
    return
  }
  syncing.value = true
  try {
    await sync.pushState()
    toast.success('已同步当前播放状态')
  } catch {
    toast.error('同步失败，请检查网络')
  } finally {
    syncing.value = false
  }
}

function handleLogout() {
  sync.stop()
  sync.destroy()
  auth.logout()
  router.push('/login')
}

function platformIcon(platform) {
  if (platform === 'qt' || platform === 'desktop') return Monitor
  if (platform === 'web') return Tablet
  return Smartphone
}

function formatTime(ts) {
  if (!ts) return '未知'
  const d = new Date(ts)
  const diff = Date.now() - d.getTime()
  if (diff < 60000) return '刚刚'
  if (diff < 3600000) return `${Math.floor(diff / 60000)} 分钟前`
  if (diff < 86400000) return `${Math.floor(diff / 3600000)} 小时前`
  return d.toLocaleDateString()
}
</script>

<template>
  <div class="p-settings">
    <h2 class="page-title gradient-text">设置</h2>

    <!-- 跨端同步 -->
    <section class="settings-section">
      <div class="section-header">
        <h3 class="section-title">跨端同步</h3>
        <button class="sync-toggle" :class="{ on: sync.syncEnabled }" @click="toggleSync">
          <span class="toggle-knob"></span>
        </button>
      </div>

      <template v-if="sync.syncEnabled">
        <div class="sync-status">
          <div class="status-row">
            <span class="status-label">本机设备</span>
            <span class="status-value">{{ sync.deviceName || sync.deviceId }}</span>
          </div>
          <div class="status-row">
            <span class="status-label">连接状态</span>
            <span class="status-value">
              <span class="dot" :class="sync.isOnline ? 'online' : 'offline'"></span>
              {{ sync.isOnline ? '在线' : '离线' }}
            </span>
          </div>
        </div>

        <button class="sync-now-btn" :disabled="syncing" @click="doSyncNow">
          <RefreshCw :size="15" :class="{ spinning: syncing }" />
          {{ syncing ? '同步中...' : '立即同步' }}
        </button>

        <!-- 设备列表 -->
        <div class="device-list">
          <div class="device-list-title">已连接设备</div>
          <div v-if="!sync.devices.length" class="device-empty">暂无其他设备</div>
          <div v-for="d in sync.devices" :key="d.deviceId" class="device-item">
            <component :is="platformIcon(d.platform)" :size="18" class="device-icon" />
            <div class="device-info">
              <div class="device-name">{{ d.deviceName || d.deviceId }}</div>
              <div class="device-meta">
                <span class="dot" :class="d.isOnline ? 'online' : 'offline'"></span>
                {{ d.isOnline ? '在线' : '离线' }} · {{ formatTime(d.lastSeenAt) }}
              </div>
            </div>
            <span v-if="d.deviceId === sync.deviceId" class="device-badge">本机</span>
          </div>
        </div>
      </template>

      <p v-else class="sync-disabled-hint">开启后，可在多设备间同步播放进度和状态</p>
    </section>

    <!-- 关于 -->
    <section class="settings-section">
      <div class="section-header">
        <h3 class="section-title">关于</h3>
      </div>
      <div class="about-row">
        <span>应用名称</span>
        <span>SonicCoveradio</span>
      </div>
      <div class="about-row">
        <span>版本</span>
        <span>v1.2.0</span>
      </div>
      <div class="about-row">
        <span>设计原则</span>
        <span>音乐纯粹性</span>
      </div>
    </section>

    <!-- 账号 -->
    <section class="settings-section">
      <div class="section-header">
        <h3 class="section-title">账号</h3>
      </div>
      <div class="about-row">
        <span>当前用户</span>
        <span>{{ auth.user?.nickname || auth.user?.username }}</span>
      </div>
      <button class="logout-btn" @click="handleLogout">退出登录</button>
    </section>
  </div>
</template>

<style lang="scss" scoped>
.p-settings {
  width: 100%;
  max-width: clamp(600px, 65vw, 960px);
  margin: 0 auto;
  padding: clamp(20px, 2.5vw, 32px) clamp(20px, 3vw, 40px) clamp(32px, 4vw, 56px);
  background: rgba(40, 40, 48, 0.45);
  backdrop-filter: blur(20px) saturate(180%);
  -webkit-backdrop-filter: blur(20px) saturate(180%);
  border-radius: clamp(16px, 2vw, 24px);
  border: 1px solid rgba(255, 255, 255, 0.08);
  box-shadow: 0 6px 24px rgba(0, 0, 0, 0.22);
  margin-top: clamp(12px, 1.5vw, 20px);
}

.page-title {
  font-family: var(--font-brand);
  font-size: clamp(22px, 2.8vw, 30px);
  font-weight: 700;
  margin-bottom: clamp(16px, 2vw, 24px);
  padding-bottom: clamp(12px, 1.5vw, 16px);
  border-bottom: 1px solid rgba(255, 255, 255, 0.06);
}

.settings-section {
  margin-bottom: 28px;
}

.section-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 16px;
}
.section-title {
  font-size: 16px;
  font-weight: 600;
  color: var(--color-text-primary);
  margin: 0;
}

/* Toggle switch */
.sync-toggle {
  width: 44px;
  height: 24px;
  border-radius: 12px;
  background: rgba(255,255,255,0.12);
  border: 1px solid rgba(255,255,255,0.08);
  cursor: pointer;
  position: relative;
  transition: background 0.24s ease;
  padding: 0;
  &.on {
    background: linear-gradient(135deg, var(--color-primary, #FF6B35), var(--color-accent, #A855F7));
    border-color: transparent;
  }
}
.toggle-knob {
  position: absolute;
  top: 2px;
  left: 2px;
  width: 18px;
  height: 18px;
  border-radius: 50%;
  background: #fff;
  transition: transform 0.24s cubic-bezier(0.22, 1, 0.36, 1);
  box-shadow: 0 2px 6px rgba(0,0,0,0.2);
  .sync-toggle.on & { transform: translateX(20px); }
}

.sync-status {
  background: rgba(255,255,255,0.04);
  border-radius: 12px;
  padding: 12px 16px;
  margin-bottom: 12px;
}
.status-row {
  display: flex;
  justify-content: space-between;
  align-items: center;
  padding: 4px 0;
  font-size: 13px;
}
.status-label { color: var(--color-text-muted); }
.status-value {
  color: var(--color-text-secondary);
  display: flex;
  align-items: center;
  gap: 6px;
}

.dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  display: inline-block;
  &.online { background: #22c55e; box-shadow: 0 0 6px rgba(34,197,94,0.5); }
  &.offline { background: #6b7280; }
}

.sync-now-btn {
  display: flex;
  align-items: center;
  gap: 6px;
  padding: 8px 18px;
  border-radius: var(--radius-full, 100px);
  font-size: 13px;
  font-weight: 600;
  color: #fff;
  background: linear-gradient(135deg, var(--color-primary, #FF6B35), var(--color-accent, #A855F7));
  border: none;
  cursor: pointer;
  transition: opacity 0.16s ease, transform 0.16s ease;
  margin-bottom: 20px;
  &:hover:not(:disabled) { opacity: 0.9; transform: scale(1.02); }
  &:disabled { opacity: 0.5; cursor: not-allowed; }
}

.spinning { animation: spin 0.8s linear infinite; }
@keyframes spin { to { transform: rotate(360deg); } }

.device-list {
  background: rgba(255,255,255,0.04);
  border-radius: 12px;
  padding: 12px 16px;
}
.device-list-title {
  font-size: 12px;
  color: var(--color-text-muted);
  margin-bottom: 10px;
  text-transform: uppercase;
  letter-spacing: 0.5px;
}
.device-empty {
  font-size: 13px;
  color: var(--color-text-muted);
  padding: 8px 0;
}
.device-item {
  display: flex;
  align-items: center;
  gap: 12px;
  padding: 8px 0;
  border-top: 1px solid rgba(255,255,255,0.04);
  &:first-of-type { border-top: none; }
}
.device-icon {
  color: var(--color-text-muted);
  flex-shrink: 0;
}
.device-info { flex: 1; min-width: 0; }
.device-name {
  font-size: 13px;
  font-weight: 500;
  color: var(--color-text-primary);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
.device-meta {
  font-size: 11px;
  color: var(--color-text-muted);
  display: flex;
  align-items: center;
  gap: 4px;
  margin-top: 2px;
}
.device-badge {
  font-size: 10px;
  padding: 2px 8px;
  border-radius: 100px;
  background: rgba(255,107,53,0.15);
  color: var(--color-primary, #FF6B35);
  font-weight: 600;
  flex-shrink: 0;
}

.sync-disabled-hint {
  font-size: 13px;
  color: var(--color-text-muted);
  padding: 4px 0;
}

.about-row {
  display: flex;
  justify-content: space-between;
  align-items: center;
  padding: 8px 0;
  font-size: 13px;
  color: var(--color-text-secondary);
  border-top: 1px solid rgba(255,255,255,0.04);
  &:first-of-type { border-top: none; }
  span:first-child { color: var(--color-text-muted); }
}

.logout-btn {
  margin-top: 12px;
  padding: 8px 18px;
  border-radius: var(--radius-full, 100px);
  font-size: 13px;
  font-weight: 600;
  color: #f43f5e;
  background: rgba(244,63,94,0.1);
  border: 1px solid rgba(244,63,94,0.2);
  cursor: pointer;
  transition: background 0.16s ease;
  &:hover { background: rgba(244,63,94,0.18); }
}
</style>
