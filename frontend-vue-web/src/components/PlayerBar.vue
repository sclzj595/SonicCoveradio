<script setup>
import { ref, watch, computed, onMounted, onUnmounted } from 'vue'
import { usePlayerStore } from '@/store/player'
import { formatTime, formatDuration } from '@/utils/format'
import FullScreenLyric from './FullScreenLyric.vue'
import { SkipBack, Play, Pause, SkipForward, List, Repeat, Repeat1, Shuffle, Volume2, AlignJustify, Gauge } from 'lucide-vue-next'
import { useSync } from '@/composables/useSync'

const player = usePlayerStore()

const showLyric = ref(false)
const isDragging = ref(false)
const dragValue = ref(0)
const hoverPct = ref(-1)
const tooltipX = ref(0)

const showPlaylistMenu = ref(false)
  const showModeMenu = ref(false)
  const showSpeedMenu = ref(false)
  const syncRef = ref(null)

  const speedOptions = [0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0]

function onProgressClick(e) {
  if (isDragging.value) return
  const rect = e.currentTarget.getBoundingClientRect()
  const pct = Math.max(0, Math.min(100, ((e.clientX - rect.left) / rect.width) * 100))
  player.seekPercent(pct)
}

function onProgressDown(e) {
  isDragging.value = true
  onDrag(e)
}

function onDrag(e) {
  if (!isDragging.value) return
  const rect = e.currentTarget.getBoundingClientRect()
  const pct = Math.max(0, Math.min(100, ((e.clientX - rect.left) / rect.width) * 100))
  dragValue.value = pct
}

function onDragEnd() {
  if (!isDragging.value) return
  isDragging.value = false
  player.seekPercent(dragValue.value)
}

function onProgressHover(e) {
  const rect = e.currentTarget.getBoundingClientRect()
  hoverPct.value = Math.max(0, Math.min(100, ((e.clientX - rect.left) / rect.width) * 100))
  tooltipX.value = e.clientX - rect.left
}

function onProgressLeave() {
  hoverPct.value = -1
}

const displayProgress = ref(0)
watch(() => [player.progress, isDragging.value], () => {
  displayProgress.value = isDragging.value ? dragValue.value : player.progress
})

const modeTitle = computed(() => {
  const map = { order: '顺序播放', loop: '单曲循环', random: '随机播放' }
  return map[player.playMode] || '顺序播放'
})

const modeIcon = computed(() => {
  const map = { order: 'repeat', loop: 'repeat-1', random: 'shuffle' }
  return map[player.playMode] || 'repeat'
})

function onVolumeClick(e) {
  const rect = e.currentTarget.getBoundingClientRect()
  player.setVolume((e.clientX - rect.left) / rect.width)
}

function onKeydown(e) {
  if (e.code === 'Space' && e.target === document.body) {
    e.preventDefault()
    player.togglePlay()
  }
}

function selectTrack(index) {
  if (index >= 0 && index < player.queue.length) {
    player.queueIndex = index
    player.play(player.queue[index])
  }
  showPlaylistMenu.value = false
}

function setPlayMode(mode) {
  player.playMode = mode
  showModeMenu.value = false
}

// ★ 清理重复 import（onMounted/onUnmounted 已在上方统一引入）
onMounted(() => {
  syncRef.value = useSync()
  const token = localStorage.getItem('accessToken')
  if (token) {
    syncRef.value.start()
  }
  window.addEventListener('keydown', onKeydown)
  window.addEventListener('mouseup', onGlobalMouseUp)
  document.addEventListener('click', onDocumentClick)
})
onUnmounted(() => {
  syncRef.value?.stop()
  window.removeEventListener('keydown', onKeydown) 
  window.removeEventListener('mouseup', onGlobalMouseUp)
  document.removeEventListener('click', onDocumentClick)
})

function onGlobalMouseUp() { if (isDragging.value) onDragEnd() }

function onDocumentClick(e) {
  const target = e.target
  if (!target.closest('.playlist-menu-container') && !target.closest('.playlist-btn')) {
    showPlaylistMenu.value = false
  }
  if (!target.closest('.mode-menu-container') && !target.closest('.mode-btn')) {
    showModeMenu.value = false
  }
  if (!target.closest('.speed-menu-container') && !target.closest('.speed-btn')) {
    showSpeedMenu.value = false
  }
}

function setSpeed(speed) {
  player.setPlaybackSpeed(speed)
  showSpeedMenu.value = false
}
</script>

<template>
  <transition name="slide-up">
    <div v-if="player.current" class="player-bar frosted-card">
    <div class="bar-inner">
      <!-- 左：封面 + 信息 -->
      <div class="left">
        <div class="cover-sm" @click="showLyric = !showLyric" title="点击查看歌词">
          <img v-if="player.current.cover" :src="player.current.cover" alt="" />
          <div v-else class="cover-sm-ph"></div>
        </div>
        <div class="meta">
          <div class="song-name">{{ player.current.name }}</div>
          <div class="song-artist">{{ player.current.artist || '未知歌手' }}</div>
          <div v-if="player.error" class="play-error" @click="player.clearError">{{ player.error }}</div>
        </div>
      </div>

      <!-- 中：控制 -->
      <div class="center">
        <div class="ctrls">
          <button class="ctrl-btn" title="上一首" @click="player.prev">
            <SkipBack :size="18" fill="currentColor" />
          </button>
          <button class="ctrl-btn" @click="player.togglePlay">
            <Pause v-if="player.isPlaying" :size="28" fill="currentColor" />
            <Play v-else :size="28" fill="currentColor" />
          </button>
          <button class="ctrl-btn" title="下一首" @click="player.next">
            <SkipForward :size="18" fill="currentColor" />
          </button>
          
          <!-- 播放列表按钮 -->
          <div class="playlist-menu-container" @click.stop>
            <button class="ctrl-btn playlist-btn" title="播放列表" @click="showPlaylistMenu = !showPlaylistMenu">
              <List :size="16" />
            </button>
            <transition name="fade">
              <div v-if="showPlaylistMenu" class="playlist-dropdown">
                <div class="dropdown-header">
                  <span class="dropdown-title">播放列表</span>
                  <span class="dropdown-count">{{ player.queue.length }} 首</span>
                </div>
                <div class="dropdown-list">
                  <div 
                    v-for="(song, index) in player.queue" 
                    :key="song.musicId"
                    class="dropdown-item"
                    :class="{ active: index === player.queueIndex }"
                    @click="selectTrack(index)"
                  >
                    <span class="track-num">{{ index + 1 }}</span>
                    <div class="track-info">
                      <span class="track-name">{{ song.name }}</span>
                      <span class="track-artist">{{ song.artist }}</span>
                    </div>
                    <svg v-if="index === player.queueIndex && player.isPlaying" width="12" height="12" viewBox="0 0 24 24" fill="currentColor"><polygon points="6,3 20,12 6,21"/></svg>
                  </div>
                  <div v-if="player.queue.length === 0" class="dropdown-empty">暂无歌曲</div>
                </div>
              </div>
            </transition>
          </div>

          <!-- 播放模式按钮 -->
          <div class="mode-menu-container" @click.stop>
            <button class="ctrl-btn mode-btn" :title="modeTitle" @click="showModeMenu = !showModeMenu">
              <Repeat v-if="player.playMode === 'order'" :size="16" />
              <Repeat1 v-else-if="player.playMode === 'loop'" :size="16" />
              <Shuffle v-else :size="16" />
            </button>
            <transition name="fade">
              <div v-if="showModeMenu" class="mode-dropdown">
                <div 
                  class="dropdown-item"
                  :class="{ active: player.playMode === 'order' }"
                  @click="setPlayMode('order')"
                >
                  <Repeat :size="16" />
                  <span>顺序播放</span>
                </div>
                <div 
                  class="dropdown-item"
                  :class="{ active: player.playMode === 'loop' }"
                  @click="setPlayMode('loop')"
                >
                  <Repeat1 :size="16" />
                  <span>单曲循环</span>
                </div>
                <div 
                  class="dropdown-item"
                  :class="{ active: player.playMode === 'random' }"
                  @click="setPlayMode('random')"
                >
                  <Shuffle :size="16" />
                  <span>随机播放</span>
                </div>
              </div>
            </transition>
          </div>
        </div>
        <div class="progress-wrap">
          <span class="time">{{ formatDuration(player.currentTime * 1000) }}</span>
          <div
            class="progress-bar"
            @click="onProgressClick"
            @mousedown.prevent="onProgressDown"
            @mousemove="onDrag"
            @mouseenter="onProgressHover"
            @mousemove.capture="onProgressHover"
            @mouseup="onDragEnd"
            @mouseleave="onDragEnd; onProgressLeave()"
          >
            <div class="progress-fill" :style="{ width: displayProgress + '%' }" />
            <div class="progress-thumb" :style="{ left: displayProgress + '%' }" />
            <div v-if="hoverPct >= 0" class="time-tooltip" :style="{ left: tooltipX + 'px' }">
              {{ formatDuration((hoverPct / 100) * player.duration * 1000) }}
            </div>
          </div>
          <span class="time">{{ formatDuration(player.duration * 1000) }}</span>
        </div>
      </div>

      <!-- 右：倍速 + 音量 + 歌词 -->
      <div class="right">
        <button class="ctrl-btn" @click="showLyric = !showLyric">
          <AlignJustify :size="18" />
        </button>
        <div class="speed-menu-container" @click.stop>
          <button class="ctrl-btn speed-btn" title="倍速" @click="showSpeedMenu = !showSpeedMenu">
            <Gauge :size="16" />
            <span class="speed-label">{{ player.playbackSpeed }}x</span>
          </button>
          <transition name="fade">
            <div v-if="showSpeedMenu" class="speed-dropdown">
              <div
                v-for="speed in speedOptions"
                :key="speed"
                class="dropdown-item"
                :class="{ active: player.playbackSpeed === speed }"
                @click="setSpeed(speed)"
              >
                <span>{{ speed }}x</span>
              </div>
            </div>
          </transition>
        </div>
        <div class="vol-wrap" @click="onVolumeClick">
          <Volume2 :size="16" />
          <div class="vol-bar">
            <div class="vol-fill" :style="{ width: player.volume * 100 + '%' }" />
          </div>
        </div>
      </div>
    </div>

    <FullScreenLyric :show="showLyric" @close="showLyric = false" />
  </div>
  </transition>
</template>

<style lang="scss" scoped>
.player-bar {
  position: fixed;
  bottom: 0;
  left: 0;
  right: 0;
  z-index: 100;
  padding: 8px 16px 16px;

  @media (max-width: 768px) {
    padding: 6px 12px 12px;
  }

  .bar-inner {
    height: 72px;
    display: flex;
    align-items: center;
    padding: 0 var(--space-lg) 0 56px;
    gap: var(--space-lg);
    // ★ P0修复：使用 CSS 变量替代硬编码暗色背景（原则四：统一设计语言）
    background: var(--surface-strong);
    backdrop-filter: blur(24px) saturate(180%);
    -webkit-backdrop-filter: blur(24px) saturate(180%);
    border-radius: 24px;
    border: 1px solid var(--surface-border);
    box-shadow: var(--shadow-md),
      inset 0 1px 0 var(--surface-border);

    @media (max-width: 768px) {
      height: 64px;
      padding: 0 12px;
      gap: 8px;
      border-radius: 20px;
    }
  }
}

.left {
  display: flex;
  align-items: center;
  gap: var(--space-md);
  width: 240px;
  min-width: 0;
  flex-shrink: 0;

  @media (max-width: 768px) {
    width: 160px;
  }
  @media (max-width: 480px) {
    width: auto;
    gap: 10px;
  }
}

.cover-sm {
  width: 48px;
  height: 48px;
  border-radius: 8px;
  overflow: hidden;
  flex-shrink: 0;

  img { width: 100%; height: 100%; object-fit: cover; }

  @media (max-width: 480px) {
    width: 40px;
    height: 40px;
  }
}

.cover-sm-ph {
  width: 100%;
  height: 100%;
  background: var(--surface-strong);  /* small cover fallback */
}

.meta {
  min-width: 0;
  overflow: hidden;
}

.song-name {
  font-size: 13px;
  font-weight: 500;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.song-artist {
  font-size: 12px;
  color: var(--color-text-muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;

  @media (max-width: 480px) {
    display: none;
  }
}

.play-error {
  font-size: 11px;
  color: #f43f5e;
  margin-top: 2px;
  cursor: pointer;
}

.center {
  flex: 1;
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 4px;
  min-width: 0;

  @media (max-width: 480px) {
    gap: 2px;
  }
}

.ctrls {
  display: flex;
  align-items: center;
  gap: 16px;

  @media (max-width: 768px) {
    gap: 12px;
  }
  @media (max-width: 480px) {
    gap: 8px;
  }
}

.ctrl-btn {
  color: var(--color-text-primary);
  display: flex;
  align-items: center;
  justify-content: center;
  width: 36px;
  height: 36px;
  border-radius: 999px;
  border: none;
  background: none;
  cursor: pointer;
  transition: background 0.16s ease;
  flex-shrink: 0;
  position: relative;
  &:hover { background: var(--color-surface-hover); }

  @media (max-width: 480px) {
    width: 32px;
    height: 32px;
  }
}

.progress-wrap {
  display: flex;
  align-items: center;
  gap: 8px;
  width: 100%;
  max-width: 500px;

  @media (max-width: 768px) {
    max-width: 300px;
  }
  @media (max-width: 480px) {
    max-width: none;
    gap: 4px;
  }
}

.time {
  font-size: 11px;
  color: var(--color-text-muted);
  font-variant-numeric: tabular-nums;
  min-width: 36px;
  flex-shrink: 0;

  @media (max-width: 480px) {
    display: none;
  }
}

.progress-bar {
  flex: 1;
  height: 4px;
  background: var(--color-border-strong);
  border-radius: 2px;
  cursor: pointer;
  position: relative;

  &:hover {
    height: 6px;
    .progress-thumb { opacity: 1; transform: translate(-50%, -50%) scale(1); }
  }
}

.progress-fill {
  height: 100%;
  background: var(--gradient-brand);
  border-radius: 2px;
  transition: width 0.1s linear;
}

.progress-thumb {
  position: absolute;
  top: 50%;
  width: 12px;
  height: 12px;
  border-radius: 50%;
  background: var(--color-primary);
  transform: translate(-50%, -50%) scale(0.7);  /* ★ 默认可见小圆点 */
  opacity: 0.55;                                  /* ★ 半透明可见 */
  transition: opacity 0.16s ease, transform 0.16s ease;
  box-shadow: 0 0 6px rgba(255, 107, 53, 0.4);
}

.time-tooltip {
  position: absolute;
  bottom: 100%;
  transform: translateX(-50%);
  padding: 3px 8px;
  margin-bottom: 8px;
  background: var(--surface-strong);
  border: 1px solid var(--surface-border);
  border-radius: 6px;
  font-size: 11px;
  color: var(--color-text-primary);
  white-space: nowrap;
  pointer-events: none;
  backdrop-filter: blur(8px);
  -webkit-backdrop-filter: blur(8px);
  font-variant-numeric: tabular-nums;
}

.right {
  display: flex;
  align-items: center;
  gap: var(--space-md);
  width: 160px;
  justify-content: flex-end;
  flex-shrink: 0;

  @media (max-width: 640px) {
    width: auto;
    gap: 10px;
  }
}

.vol-wrap {
  display: flex;
  align-items: center;
  gap: 6px;
  color: var(--color-text-muted);
  cursor: pointer;

  @media (max-width: 640px) {
    display: none;
  }
}

.vol-bar {
  width: 60px;
  height: 3px;
  background: var(--color-border-strong);
  border-radius: 2px;
}

.vol-fill {
  height: 100%;
  background: var(--color-text-secondary);
  border-radius: 2px;
}

.slide-up-enter-active { transition: transform 0.35s cubic-bezier(0.22, 0.61, 0.36, 1), opacity 0.25s ease; }
.slide-up-leave-active { transition: transform 0.25s ease, opacity 0.2s ease; }
.slide-up-enter-from { transform: translateY(100%); opacity: 0; }
.slide-up-leave-to { transform: translateY(100%); opacity: 0; }

.fade-enter-active,
.fade-leave-active {
  transition: opacity 0.16s ease, transform 0.16s ease;
}

.fade-enter-from,
.fade-leave-to {
  opacity: 0;
  transform: translateY(-8px);
}

.playlist-menu-container,
.mode-menu-container {
  position: relative;
}

.playlist-dropdown,
.mode-dropdown {
  position: absolute;
  bottom: calc(100% + 8px);
  right: 0;
  background: var(--surface-strong);
  border: 1px solid var(--surface-border);
  border-radius: 16px;
  box-shadow: 0 12px 40px rgba(0, 0, 0, 0.25);
  backdrop-filter: blur(20px);
  -webkit-backdrop-filter: blur(20px);
  overflow: hidden;
  z-index: 1000;
  min-width: 260px;
}

.playlist-dropdown {
  max-height: 380px;
}

.dropdown-header {
  display: flex;
  justify-content: space-between;
  align-items: center;
  padding: 12px 16px;
  border-bottom: 1px solid var(--surface-border);
}

.dropdown-title {
  font-size: 13px;
  font-weight: 600;
  color: var(--color-text-primary);
}

.dropdown-count {
  font-size: 12px;
  color: var(--color-text-muted);
}

.dropdown-list {
  max-height: 320px;
  overflow-y: auto;
  overflow-x: hidden;
  scrollbar-width: thin;
  scrollbar-color: var(--scrollbar-thumb, var(--surface-border)) var(--scrollbar-track, transparent);
  &::-webkit-scrollbar {
    width: 4px;
    height: 0;
  }
  &::-webkit-scrollbar-thumb {
    background: var(--scrollbar-thumb, var(--surface-border));
    border-radius: 2px;
    &:hover {
      background: var(--accent);
    }
  }
  &::-webkit-scrollbar-track {
    background: var(--scrollbar-track, transparent);
  }
}

.dropdown-item {
  display: flex;
  align-items: center;
  gap: 10px;
  padding: 10px 16px;
  cursor: pointer;
  transition: background 0.12s ease;

  &:hover {
    background: rgba(255, 107, 53, 0.12);
  }

  &.active {
    background: rgba(168, 85, 247, 0.15);
    
    .track-name {
      color: var(--color-primary);
    }
  }
}

.track-num {
  font-size: 12px;
  color: var(--color-text-muted);
  width: 20px;
  text-align: right;
}

.track-info {
  flex: 1;
  min-width: 0;
}

.track-name {
  font-size: 13px;
  color: var(--color-text-primary);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.track-artist {
  font-size: 11px;
  color: var(--color-text-muted);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

.dropdown-empty {
  padding: 20px;
  text-align: center;
  font-size: 13px;
  color: var(--color-text-muted);
}

.mode-dropdown {
  min-width: 180px;
}

.mode-dropdown .dropdown-item {
  justify-content: flex-start;
  gap: 10px;

  span {
    font-size: 13px;
    color: var(--color-text-primary);
  }

  &.active span {
    color: var(--color-primary);
  }
}

.speed-btn {
  display: flex;
  align-items: center;
  gap: 4px;
}

.speed-label {
  font-size: 12px;
  color: var(--color-text-muted);
}

.speed-menu-container {
  position: relative;
}

.speed-dropdown {
  position: absolute;
  bottom: calc(100% + 8px);
  right: 0;
  background: var(--surface-strong);
  border: 1px solid var(--surface-border);
  border-radius: 16px;
  box-shadow: 0 12px 40px rgba(0, 0, 0, 0.25);
  backdrop-filter: blur(20px);
  -webkit-backdrop-filter: blur(20px);
  overflow: hidden;
  z-index: 1000;
  min-width: 120px;
}

.speed-dropdown .dropdown-item {
  justify-content: center;

  span {
    font-size: 13px;
    color: var(--color-text-primary);
  }

  &.active {
    background: rgba(168, 85, 247, 0.15);
    
    span {
      color: var(--color-primary);
    }
  }
}
</style>


