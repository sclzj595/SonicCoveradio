<script setup>
import { ref, watch, computed } from 'vue'
import { usePlayerStore } from '@/store/player'
import { storeToRefs } from 'pinia'
import { getLyric } from '@/api/modules/music'
import api from '@/api/request'
import { parseLrc, findLrcIndex } from '@/utils/lrc'

const props = defineProps({
  show: { type: Boolean, default: false }
})

const emit = defineEmits(['close'])

const player = usePlayerStore()
// ★ 使用 storeToRefs 确保响应式链路正确
const { currentTime, current: currentSong } = storeToRefs(player)

const lrcItems = ref([])
const isOpen = ref(false)

watch(() => props.show, async (v) => {
  if (v) {
    isOpen.value = true
    lrcItems.value = []
    let lrcText = ''
    if (currentSong.value?.musicId) {
      try {
        const d = await getLyric(currentSong.value.musicId)
        lrcText = d?.lrc || ''
      } catch { /* 无歌词 */ }
    }
    if (!lrcText && currentSong.value?.sourceId) {
      try {
        const d2 = await api.get('/netease/lyric', { params: { id: currentSong.value.sourceId } })
        lrcText = d2?.lyric || ''
      } catch { /* 无歌词 */ }
    }
    if (lrcText) {
      lrcItems.value = parseLrc(lrcText)
    }
  } else {
    isOpen.value = false
  }
})

const currentIndex = computed(() => findLrcIndex(lrcItems.value, currentTime.value))
</script>

<template>
  <transition name="drawer">
    <div v-if="isOpen" class="lyric-overlay" @click.self="emit('close')">
      <div class="lyric-drawer frosted-card">
        <div class="drawer-header">
          <span class="drawer-title">歌词</span>
          <button class="close-btn" @click="emit('close')">
            <svg width="18" height="18" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><line x1="18" y1="6" x2="6" y2="18"/><line x1="6" y1="6" x2="18" y2="18"/></svg>
          </button>
        </div>
        <div class="lyric-list" v-if="lrcItems.length">
          <p
            v-for="(line, i) in lrcItems"
            :key="i"
            :class="{ active: i === currentIndex }"
            class="lyric-line"
          >{{ line.text }}</p>
        </div>
        <div v-else class="lyric-empty">
          <p>暂无歌词</p>
        </div>
      </div>
    </div>
  </transition>
</template>

<style lang="scss" scoped>
.lyric-overlay {
  position: fixed;
  inset: 0;
  z-index: 200;
  background: rgba(0,0,0,0.5);
  display: flex;
  align-items: flex-end;
  justify-content: center;
}

.lyric-drawer {
  width: 100%;
  max-width: 600px;
  max-height: 70vh;
  border-radius: var(--radius-lg) var(--radius-lg) 0 0;
  display: flex;
  flex-direction: column;
  overflow: hidden;
  border-bottom: none;
}

.drawer-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: var(--space-md) var(--space-lg);
  border-bottom: 1px solid var(--color-border);
}

.drawer-title {
  font-family: var(--font-brand);
  font-size: 16px;
  font-weight: 600;
}

.close-btn {
  color: var(--color-text-muted);
  &:hover { color: var(--color-text-primary); }
}

.lyric-list {
  flex: 1;
  overflow-y: auto;
  padding: var(--space-lg);
  text-align: center;
}

.lyric-line {
  padding: 8px 0;
  font-size: 15px;
  color: var(--color-text-muted);
  transition: color var(--transition-fast), font-size var(--transition-fast), font-weight var(--transition-fast);
  line-height: 1.8;
  /* ★ 长歌词自动换行：防止横向溢出 */
  word-break: break-word;
  overflow-wrap: break-word;
  white-space: normal;
  overflow: hidden;

  &.active {
    color: var(--color-primary);
    font-size: 17px;
    font-weight: 600;
  }
}

.lyric-empty {
  padding: 40px;
  text-align: center;
  color: var(--color-text-muted);
}

// 上滑动画
.drawer-enter-active { transition: opacity 0.3s ease, transform 0.3s cubic-bezier(0.22, 0.61, 0.36, 1); }
.drawer-leave-active { transition: opacity 0.25s ease, transform 0.25s ease; }
.drawer-enter-from { opacity: 0; transform: translateY(100%); }
.drawer-leave-to { opacity: 0; transform: translateY(100%); }
</style>
