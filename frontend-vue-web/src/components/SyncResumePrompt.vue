<script setup>
import { ref, watch, onUnmounted } from 'vue'
import { useSyncStore } from '@/store/sync'
import { usePlayerStore } from '@/store/player'
import { getDetail } from '@/api/modules/music'
import { useToast } from '@/composables/useToast'
import { Play, X } from 'lucide-vue-next'

const sync = useSyncStore()
const player = usePlayerStore()
const toast = useToast()

const visible = ref(false)
const resuming = ref(false)
let dismissTimer = null

const resumeData = ref(null)

watch(() => sync.pendingResume, (state) => {
  if (!state || !state.musicId) {
    visible.value = false
    return
  }
  resumeData.value = state
  visible.value = true
  // 15 秒后自动消失
  clearTimeout(dismissTimer)
  dismissTimer = setTimeout(() => dismiss(), 15000)
})

function dismiss() {
  visible.value = false
  sync.pendingResume = null
  clearTimeout(dismissTimer)
}

async function doResume() {
  if (!resumeData.value || resuming.value) return
  resuming.value = true
  const state = resumeData.value
  const musicId = state.musicId
  const seekMs = state.positionMs || 0

  try {
    const song = await getDetail(musicId)
    if (!song || !song.name) {
      toast.error('无法获取歌曲信息')
      dismiss()
      return
    }
    await player.play(song)
    // 等待音频加载后 seek 到远端进度
    if (seekMs > 500) {
      setTimeout(() => {
        player.seek(seekMs / 1000)
      }, 800)
    }
    toast.success(`正在从 ${state.activeDeviceName || '其他设备'} 继续`)
    dismiss()
  } catch (e) {
    toast.error('恢复播放失败')
    dismiss()
  } finally {
    resuming.value = false
  }
}

onUnmounted(() => clearTimeout(dismissTimer))
</script>

<template>
  <transition name="resume-slide">
    <div v-if="visible && resumeData" class="sync-resume-prompt frosted-card">
      <div class="resume-cover">
        <img v-if="resumeData.coverUrl" :src="resumeData.coverUrl" alt="" />
        <div v-else class="cover-placeholder">
          <svg width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.5">
            <path d="M9 18V5l12-2v13"/><circle cx="6" cy="18" r="3"/><circle cx="18" cy="16" r="3"/>
          </svg>
        </div>
      </div>
      <div class="resume-info">
        <div class="resume-label">从 {{ resumeData.activeDeviceName || '其他设备' }} 继续</div>
        <div class="resume-title">{{ resumeData.name || resumeData.musicName }}</div>
        <div class="resume-artist">{{ resumeData.artist }}</div>
      </div>
      <div class="resume-actions">
        <button class="resume-btn" :disabled="resuming" @click="doResume">
          <Play :size="14" />
          <span>{{ resuming ? '恢复中...' : '继续播放' }}</span>
        </button>
        <button class="dismiss-btn" @click="dismiss">
          <X :size="16" />
        </button>
      </div>
    </div>
  </transition>
</template>

<style lang="scss" scoped>
.sync-resume-prompt {
  position: fixed;
  top: 76px;
  left: 50%;
  transform: translateX(-50%);
  z-index: 9000;
  display: flex;
  align-items: center;
  gap: 12px;
  padding: 12px 16px;
  border-radius: var(--radius-lg, 16px);
  background: rgba(40, 40, 48, 0.85);
  backdrop-filter: blur(24px) saturate(180%);
  -webkit-backdrop-filter: blur(24px) saturate(180%);
  border: 1px solid rgba(255, 255, 255, 0.1);
  box-shadow: 0 8px 32px rgba(0, 0, 0, 0.28);
  min-width: 340px;
  max-width: 480px;
}

.resume-cover {
  flex-shrink: 0;
  width: 48px;
  height: 48px;
  border-radius: 10px;
  overflow: hidden;
  background: var(--color-surface-hover, rgba(255,255,255,0.06));
  display: flex;
  align-items: center;
  justify-content: center;
  color: var(--color-text-muted);
  img { width: 100%; height: 100%; object-fit: cover; }
}

.resume-info {
  flex: 1;
  min-width: 0;
}
.resume-label {
  font-size: 11px;
  color: var(--color-text-muted);
  margin-bottom: 2px;
}
.resume-title {
  font-size: 14px;
  font-weight: 600;
  color: var(--color-text-primary);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
.resume-artist {
  font-size: 12px;
  color: var(--color-text-secondary);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.resume-actions {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-shrink: 0;
}
.resume-btn {
  display: flex;
  align-items: center;
  gap: 5px;
  padding: 7px 14px;
  border-radius: var(--radius-full, 100px);
  font-size: 12px;
  font-weight: 600;
  color: #fff;
  background: linear-gradient(135deg, var(--color-primary, #FF6B35), var(--color-accent, #A855F7));
  border: none;
  cursor: pointer;
  transition: opacity 0.16s ease, transform 0.16s ease;
  &:hover:not(:disabled) { opacity: 0.9; transform: scale(1.03); }
  &:disabled { opacity: 0.5; cursor: not-allowed; }
}
.dismiss-btn {
  width: 30px;
  height: 30px;
  display: flex;
  align-items: center;
  justify-content: center;
  border-radius: var(--radius-full, 100px);
  color: var(--color-text-muted);
  border: none;
  background: none;
  cursor: pointer;
  transition: background 0.16s ease, color 0.16s ease;
  &:hover { background: var(--color-surface-hover, rgba(255,255,255,0.08)); color: var(--color-text-primary); }
}

.resume-slide-enter-active { transition: all 0.3s cubic-bezier(0.22, 1, 0.36, 1); }
.resume-slide-leave-active { transition: all 0.22s ease; }
.resume-slide-enter-from { opacity: 0; transform: translateX(-50%) translateY(-16px); }
.resume-slide-leave-to { opacity: 0; transform: translateX(-50%) translateY(-10px); }

@media (max-width: 640px) {
  .sync-resume-prompt {
    min-width: auto;
    width: calc(100% - 32px);
    max-width: none;
  }
}
</style>
