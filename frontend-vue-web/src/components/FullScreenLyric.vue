<script setup>
import { ref, watch, computed, onMounted, onUnmounted, nextTick } from 'vue'
import { usePlayerStore } from '@/store/player'
import { storeToRefs } from 'pinia'
import { getLyric } from '@/api/modules/music'
import api from '@/api/request'
import { parseLrc, parseLrcWithTranslation, findLrcIndex } from '@/utils/lrc'
import { formatDuration } from '@/utils/format'
import { ChevronLeft, Heart, SkipBack, Play, Pause, SkipForward, Repeat, Repeat1, Shuffle } from 'lucide-vue-next'

const props = defineProps({ show: { type: Boolean, default: false } })
const emit = defineEmits(['close'])

const player = usePlayerStore()
const { currentTime, duration, isPlaying, current: currentSong, playMode, isFavorite } = storeToRefs(player)

const lrcItems = ref([])
const lrcLoaded = ref(false)
const isOpen = ref(false)
const lrcScrollRef = ref(null)

const controlsVisible = ref(true)
let hideTimer = null
function resetHideTimer() {
  controlsVisible.value = true
  if (hideTimer) clearTimeout(hideTimer)
  hideTimer = setTimeout(() => {
    controlsVisible.value = false
  }, 3000)  /* ★ 从 2s 延长到 3s，减少误触发 */
}

const vinylRef = ref(null)
let vinylAngle = 0
let vinylTargetSpeed = 0
let vinylCurrentSpeed = 0
let vinylAnimId = null

// ★ P1修复：尊重 prefers-reduced-motion（原则四 + 无障碍）
const prefersReducedMotion = ref(false)
let reducedMotionQuery = null

function updateVinylAnimation() {
  if (prefersReducedMotion.value) {
    // reduced-motion 下直接设置为静态，不执行动画循环
    if (vinylRef.value) {
      vinylRef.value.style.transform = 'rotate(0deg) scale(1)'
    }
    return
  }
  vinylCurrentSpeed += (vinylTargetSpeed - vinylCurrentSpeed) * 0.05
  const degPerFrame = (vinylCurrentSpeed / 60) * 360 / 60
  vinylAngle += degPerFrame
  const scale = 1 + Math.sin(Date.now() / 3000) * 0.01
  if (vinylRef.value) {
    vinylRef.value.style.transform = `rotate(${vinylAngle}deg) scale(${scale})`
  }
  if (vinylCurrentSpeed > 0.01 || vinylTargetSpeed > 0) {
    vinylAnimId = requestAnimationFrame(updateVinylAnimation)
  }
}

watch(isPlaying, (playing) => {
  vinylTargetSpeed = playing ? 1.5 : 0
  if (prefersReducedMotion.value) return   // reduced-motion 下不启动动画
  if (playing && !vinylAnimId) {
    updateVinylAnimation()
  }
})

const ctrlButtonsRef = ref([])
function updateProximity(e) {
  const mouseX = e.clientX
  const mouseY = e.clientY
  ctrlButtonsRef.value.forEach(btn => {
    if (!btn) return
    const rect = btn.getBoundingClientRect()
    const centerX = rect.left + rect.width / 2
    const centerY = rect.top + rect.height / 2
    const distance = Math.sqrt(
      Math.pow(mouseX - centerX, 2) + 
      Math.pow(mouseY - centerY, 2)
    )
    const weight = Math.max(0, 1 - distance / 120)
    btn.style.transform = `scale(${1 + weight * 0.1})`
    btn.style.boxShadow = `0 0 ${weight * 10}px rgba(255, 107, 53, ${weight})`
  })
}

// ========== Iter1: 动态背景渐变 ==========
const bgGradient = ref('rgba(10,7,16,0.95)')
const coverOldSrc = ref('')
const coverTransitioning = ref(false)
const coverOldBlur = ref(false)
const coverOldFade = ref(false)

function extractDominantColor(imgEl) {
  try {
    const canvas = document.createElement('canvas')
    canvas.width = 16; canvas.height = 16
    const ctx = canvas.getContext('2d')
    ctx.drawImage(imgEl, 0, 0, 16, 16)
    const data = ctx.getImageData(0, 0, 16, 16).data
    const hist = {}
    for (let i = 0; i < data.length; i += 4) {
      // 量化颜色
      const r = Math.min(240, Math.round(data[i]   / 48) * 48)
      const g = Math.min(240, Math.round(data[i+1] / 48) * 48)
      const b = Math.min(240, Math.round(data[i+2] / 48) * 48)
      const key = `${r},${g},${b}`
      hist[key] = (hist[key] || 0) + 1
    }
    let maxKey = '42,32,64'; let maxCount = 0
    for (const [k, c] of Object.entries(hist)) {
      if (c > maxCount) { maxCount = c; maxKey = k }
    }
    const [r, g, b] = maxKey.split(',').map(Number)
    return { r, g, b }
  } catch { return { r: 42, g: 32, b: 64 } }
}

function applyBackgroundFromCover(src, immediate = false) {
  if (!src) {
    bgGradient.value = 'rgba(10,7,16,0.95)'
    return
  }
  const img = new Image()
  img.crossOrigin = 'anonymous'
  img.onload = () => {
    const c = extractDominantColor(img)
    const darker = `rgb(${Math.max(5, c.r-30)},${Math.max(0, c.g-20)},${Math.max(0, c.b-15)})`
    const darkest = `rgb(${Math.max(2, c.r-50)},${Math.max(0, c.g-40)},${Math.max(0, c.b-35)})`
    const gradient = `radial-gradient(circle at 35% 30%, rgb(${c.r},${c.g},${c.b}) 0%, ${darker} 60%, ${darkest} 100%)`
    if (immediate) {
      bgGradient.value = gradient
    } else {
      // 延迟跟随封面过渡，300ms 后渐变
      setTimeout(() => { bgGradient.value = gradient }, 300)
    }
  }
  img.onerror = () => { bgGradient.value = 'rgba(10,7,16,0.95)' }
  img.src = src
}

// ★ P2: 封面过渡：旧封面 Blur(100ms) → FadeOut(200ms) → 新封面显示
let coverTransitionTimer = null
watch(() => currentSong.value?.cover, (newCover, oldCover) => {
  if (coverTransitionTimer) clearTimeout(coverTransitionTimer)
  if (oldCover && newCover && oldCover !== newCover) {
    coverOldSrc.value = oldCover
    coverTransitioning.value = true
    coverOldBlur.value = true
    coverOldFade.value = false
    // Phase 1: blur 100ms
    coverTransitionTimer = setTimeout(() => {
      coverOldFade.value = true
      // Phase 2: fade out 200ms
      coverTransitionTimer = setTimeout(() => {
        coverTransitioning.value = false
        coverOldBlur.value = false
        coverOldFade.value = false
        coverOldSrc.value = ''
      }, 200)
    }, 100)
  }
  if (newCover) {
    applyBackgroundFromCover(newCover, !oldCover)
  }
})

watch(() => props.show, async (v) => {
  if (v) {
    isOpen.value = true
    lrcItems.value = []
    lrcLoaded.value = false
    resetHideTimer()
    if (currentSong.value?.musicId || currentSong.value?.sourceId) {
      let lrcText = ''
      let tlyricText = ''
      if (currentSong.value?.musicId) {
        try {
          const d = await getLyric(currentSong.value.musicId)
          lrcText = d?.lrc || ''
          tlyricText = d?.tlyric || ''
        } catch { }
      }
      if (!lrcText && currentSong.value?.sourceId) {
        try {
          const d2 = await api.get('/netease/lyric', { params: { id: currentSong.value.sourceId } })
          lrcText = d2?.lyric || ''
          tlyricText = d2?.tlyric || ''
        } catch { }
      }
      if (lrcText) {
        lrcItems.value = parseLrcWithTranslation(lrcText, tlyricText)
      }
      lrcLoaded.value = true
    }
    // ★ 修复：如果打开时音乐已在播放，主动启动黑胶动画
    await nextTick()
    if (isPlaying.value && !vinylAnimId) {
      vinylAngle = 0
      vinylTargetSpeed = 1.5
      vinylCurrentSpeed = 0
      updateVinylAnimation()
    }
  } else {
    isOpen.value = false
    if (hideTimer) clearTimeout(hideTimer)
    if (vinylAnimId) {
      cancelAnimationFrame(vinylAnimId)
      vinylAnimId = null
    }
  }
})

const currentIndex = computed(() => findLrcIndex(lrcItems.value, currentTime.value))

watch(currentIndex, async (idx) => {
  if (idx < 0 || !lrcScrollRef.value) return
  await nextTick()
  const activeEl = lrcScrollRef.value.querySelector('.lrc-line.active')
  if (activeEl) {
    activeEl.scrollIntoView({ behavior: 'smooth', block: 'center' })
  }
})

const isDragging = ref(false)
const dragValue = ref(0)
const hoverPct = ref(-1)
const tooltipX = ref(0)

const displayProgress = computed(() => {
  if (isDragging.value) return dragValue.value
  if (duration.value > 0) return (currentTime.value / duration.value) * 100
  return 0
})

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

const modeTitle = computed(() => {
  const map = { order: '顺序', loop: '单曲循环', random: '随机' }
  return map[playMode.value] || '顺序'
})

function onKeydown(e) { if (e.key === 'Escape' && isOpen.value) emit('close') }
// ★ P1修复：prefers-reduced-motion 适配
onMounted(() => {
  reducedMotionQuery = window.matchMedia('(prefers-reduced-motion: reduce)')
  prefersReducedMotion.value = reducedMotionQuery.matches
  const handler = (e) => { prefersReducedMotion.value = e.matches }
  reducedMotionQuery.addEventListener('change', handler)
  onUnmounted(() => reducedMotionQuery?.removeEventListener('change', handler))
})
onMounted(() => window.addEventListener('keydown', onKeydown))
onUnmounted(() => window.removeEventListener('keydown', onKeydown))

function onGlobalMouseUp() { if (isDragging.value) onDragEnd() }
onMounted(() => window.addEventListener('mouseup', onGlobalMouseUp))
onUnmounted(() => window.removeEventListener('mouseup', onGlobalMouseUp))

function onMouseMove(e) {
  resetHideTimer()
  updateProximity(e)
}

function onVisibilityChange() {
  if (document.hidden) {
    if (hideTimer) clearTimeout(hideTimer)
    controlsVisible.value = true
  }
}
onMounted(() => document.addEventListener('visibilitychange', onVisibilityChange))
onUnmounted(() => document.removeEventListener('visibilitychange', onVisibilityChange))
</script>

<template>
  <transition name="lyric-page">
    <div v-if="isOpen" class="lrc-page" @click.self="emit('close')" @mousemove="onMouseMove">
      <div class="lrc-bg" :style="{ background: bgGradient }"></div>

      <div class="lrc-body">
        <div class="lrc-top">
          <button class="lrc-close" @click="emit('close')">
            <ChevronLeft :size="24" />
          </button>
          <div class="lrc-song-info">
            <div class="lrc-song-name">{{ currentSong?.name || '未知歌曲' }}</div>
            <div class="lrc-song-artist">{{ currentSong?.artist || '未知歌手' }}</div>
          </div>
          <span v-if="currentSong?.fee === 1" class="lrc-vip-tag">VIP</span>
          <span v-else-if="currentSong?.fee === 4" class="lrc-album-tag">数字专辑</span>
        </div>

        <div class="lrc-main">
          <div class="lrc-vinyl-col">
            <div class="vinyl-disc" ref="vinylRef">
              <div class="vinyl-groove"></div>
              <div class="vinyl-cover-wrap">
                <img v-if="coverOldSrc && coverTransitioning" :src="coverOldSrc" class="vinyl-cover vinyl-cover-old" :class="{ blur: coverOldBlur, fade: coverOldFade }" alt="" />
                <img v-if="currentSong?.cover" :src="currentSong.cover" class="vinyl-cover" alt="" />
                <div v-if="!currentSong?.cover && !coverOldSrc" class="vinyl-cover-ph"></div>
              </div>
              <div class="vinyl-center"></div>
            </div>
            <div class="vinyl-arm" :class="{ playing: isPlaying }"></div>
          </div>

          <div class="lrc-col">
            <div class="lrc-scroll" ref="lrcScrollRef">
              <div v-if="!lrcLoaded" class="lrc-loading">歌词加载中...</div>
              <div v-else-if="!lrcItems.length" class="lrc-empty">暂无歌词</div>
              <div v-else class="lrc-lines">
                <p
                  v-for="(line, i) in lrcItems"
                  :key="i"
                  :class="{ active: i === currentIndex, passed: i < currentIndex }"
                  class="lrc-line"
                >
                  <span class="lrc-line-text">{{ line.text }}</span>
                  <span v-if="line.translation" class="lrc-line-translation">{{ line.translation }}</span>
                </p>
              </div>
            </div>
          </div>
        </div>

        <div class="lrc-controls-area" :class="{ visible: controlsVisible }">
          <div class="lrc-progress-wrap">
            <span class="lrc-time">{{ formatDuration(currentTime * 1000) }}</span>
            <div
              class="lrc-progress-bar"
              @click="onProgressClick"
              @mousedown.prevent="onProgressDown"
              @mousemove="onDrag"
              @mouseenter="onProgressHover"
              @mousemove.capture="onProgressHover"
              @mouseup="onDragEnd"
              @mouseleave="onDragEnd; onProgressLeave()"
            >
              <div class="lrc-progress-fill" :style="{ width: displayProgress + '%' }" />
              <div class="lrc-progress-thumb" :style="{ left: displayProgress + '%' }" />
              <div v-if="hoverPct >= 0" class="lrc-time-tooltip" :style="{ left: tooltipX + 'px' }">
                {{ formatDuration((hoverPct / 100) * duration * 1000) }}
              </div>
            </div>
            <span class="lrc-time">{{ formatDuration(duration * 1000) }}</span>
          </div>

          <div class="lrc-controls">
            <button class="lrc-ctrl-btn lrc-fav-btn" :class="{ liked: isFavorite }" @click="player.toggleFavorite" title="收藏" :ref="el => { if(el) ctrlButtonsRef[0] = el }">
              <Heart :size="18" :fill="isFavorite ? 'currentColor' : 'none'" />
            </button>
            <button class="lrc-ctrl-btn" title="上一首" @click="player.prev" :ref="el => { if(el) ctrlButtonsRef[1] = el }">
              <SkipBack :size="18" fill="currentColor" />
            </button>
            <button class="lrc-ctrl-btn lrc-play-btn" @click="player.togglePlay" :ref="el => { if(el) ctrlButtonsRef[2] = el }">
              <Pause v-if="isPlaying" :size="32" fill="currentColor" />
              <Play v-else :size="32" fill="currentColor" />
            </button>
            <button class="lrc-ctrl-btn" title="下一首" @click="player.next" :ref="el => { if(el) ctrlButtonsRef[3] = el }">
              <SkipForward :size="18" fill="currentColor" />
            </button>
            <button class="lrc-ctrl-btn lrc-mode-btn" :title="modeTitle" @click="player.togglePlayMode" :ref="el => { if(el) ctrlButtonsRef[4] = el }">
              <Repeat v-if="playMode === 'order'" :size="16" />
              <Repeat1 v-else-if="playMode === 'loop'" :size="16" />
              <Shuffle v-else :size="16" />
            </button>
          </div>
        </div>
      </div>
    </div>
  </transition>
</template>

<style lang="scss" scoped>
.lrc-page {
  position: fixed; inset: 0; z-index: 300;
  display: flex; align-items: flex-end; justify-content: center;
}
.lrc-bg {
  position: absolute; inset: 0;
  backdrop-filter: blur(30px); -webkit-backdrop-filter: blur(30px);
  transition: background 0.5s ease;
}
.lrc-body {
  position: relative; z-index: 1;
  width: 100%; max-width: 960px; height: 95vh;
  display: flex; flex-direction: column;
  background: var(--surface-strong);  /* P0: theme-adaptive, replaces hardcoded rgba(20,10,35,0.8) */
  border: 1px solid rgba(255, 255, 255, 0.05);
  border-radius: 24px 24px 0 0;
  overflow: hidden;
}

.lrc-top {
  display: flex; align-items: center; gap: 12px;
  padding: 16px 24px;
  border-bottom: 1px solid rgba(255, 255, 255, 0.05);
  flex-shrink: 0;
}
.lrc-close {
  width: 36px; height: 36px; display: flex; align-items: center; justify-content: center;
  border-radius: 8px; color: #947BBC; flex-shrink: 0;
  transition: background 0.15s ease;
  &:hover { background: rgba(255, 255, 255, 0.08); color: #fff; }
}
.lrc-song-info { flex: 1; min-width: 0; }
.lrc-song-name { font-family: var(--font-brand); font-size: 18px; font-weight: 700; color: #fff; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.lrc-song-artist { font-size: 13px; color: #947BBC; margin-top: 2px; }
.lrc-vip-tag, .lrc-album-tag {
  font-size: 11px; padding: 2px 8px; border-radius: 4px; font-weight: 600; color: #fff; flex-shrink: 0;
}
.lrc-vip-tag { background: rgba(255, 107, 53, 0.8); }
.lrc-album-tag { background: rgba(168, 85, 247, 0.8); }

.lrc-main {
  flex: 1; display: flex; overflow: hidden;
  @media (max-width: 720px) { flex-direction: column; }
}

.lrc-vinyl-col {
  width: 300px; flex-shrink: 0;
  display: flex; align-items: center; justify-content: center; position: relative;
  @media (max-width: 720px) { width: 100%; height: 220px; }
}
.vinyl-disc {
  width: 200px; height: 200px; border-radius: 50%;
  background: radial-gradient(circle, #1a1a2e 0%, #0d0d1a 20%, #1a1a2e 40%, #0d0d1a 60%, #1a1a2e 80%, #0d0d1a 100%);
  position: relative;
  display: flex; align-items: center; justify-content: center;
  box-shadow: 0 0 40px rgba(168, 85, 247, 0.25), 0 8px 30px rgba(0,0,0,0.5);
}
.vinyl-groove {
  position: absolute; width: 190px; height: 190px; border-radius: 50%;
  border: 1px solid rgba(255,255,255,0.06);
}
.vinyl-cover-wrap {
  width: 120px; height: 120px; border-radius: 50%; overflow: hidden; z-index: 1;
  position: relative;
}
.vinyl-cover { width: 100%; height: 100%; object-fit: cover; }
// ★ Iter1: 旧封面过渡层（覆盖在新封面上方，Blur + FadeOut）
.vinyl-cover-old {
  position: absolute; inset: 0; z-index: 2;
  opacity: 1;
  filter: blur(0px);
  transition: opacity 0.2s ease, filter 0.1s ease;
  &.blur {
    filter: blur(10px);
  }
  &.fade {
    opacity: 0;
  }
}
.vinyl-cover-ph {
  width: 100%; height: 100%;
  background: var(--surface-strong);  /* vinyl cover fallback */
}
.vinyl-center {
  position: absolute; width: 16px; height: 16px; border-radius: 50%;
  background: #0d0d1a; border: 2px solid rgba(255,255,255,0.2); z-index: 2;
}
.vinyl-arm {
  position: absolute; right: 20px; top: 30px;
  width: 4px; height: 80px; background: rgba(255,255,255,0.3); border-radius: 2px;
  transform: rotate(25deg); transform-origin: top center;
  transition: transform 0.4s ease;
  &.playing { transform: rotate(15deg); }
  &::after {
    content: ''; position: absolute; bottom: -6px; left: -4px;
    width: 12px; height: 8px; border-radius: 50%;
    background: rgba(255,255,255,0.25);
  }
}

.lrc-col {
  flex: 1; display: flex; align-items: center; justify-content: center;
  overflow: hidden; padding: 20px 24px;
  min-width: 0;
}
.lrc-scroll {
  width: 100%; max-height: 100%; overflow-y: auto; text-align: center;
  scrollbar-width: thin; scrollbar-color: rgba(255,255,255,0.1) transparent;
  &::-webkit-scrollbar { width: 4px; }
  &::-webkit-scrollbar-thumb { background: rgba(255,255,255,0.1); border-radius: 2px; }
}
.lrc-loading, .lrc-empty { color: #6b6478; font-size: 15px; padding: 60px 0; }
.lrc-lines { padding: 40vh 0; }
.lrc-line {
  padding: 10px 0; font-size: 15px; color: rgba(107, 100, 120, 0.35);
  transition: color 0.3s ease, font-size 0.3s ease, font-weight 0.3s ease, text-shadow 0.3s ease, letter-spacing 0.3s ease;
  line-height: 1.8;
  word-break: break-word;
  overflow-wrap: break-word;
  white-space: normal;
  overflow: hidden;
  filter: blur(0.5px);
  &.passed {
    color: rgba(107, 100, 120, 0.35);
    filter: blur(0.5px);
  }
  &.active {
    color: #FF8C38;
    font-size: 20px;
    font-weight: 650;
    letter-spacing: 0.8px;
    text-shadow: 0 0 18px rgba(255, 140, 56, 0.6);
    filter: blur(0);
    animation: lyricBreath 3s ease-in-out infinite;
  }
}
@keyframes lyricBreath {
  0%, 100% { opacity: 0.92; }
  50% { opacity: 1; }
}

.lrc-controls-area {
  opacity: 0;
  transform: translateY(20px);
  transition: opacity 0.3s ease, transform 0.3s ease;
  &.visible {
    opacity: 1;
    transform: translateY(0);
  }
}

.lrc-progress-wrap {
  display: flex; align-items: center; gap: 10px;
  padding: 8px 32px;
  flex-shrink: 0;
  @media (max-width: 720px) { padding: 8px 16px; gap: 6px; }
}
.lrc-time {
  font-size: 11px; color: #6b6478;
  font-variant-numeric: tabular-nums;
  min-width: 36px; flex-shrink: 0;
}
.lrc-progress-bar {
  flex: 1; height: 4px;
  background: rgba(255,255,255,0.08);
  border-radius: 2px; cursor: pointer;
  position: relative;
  &:hover {
    height: 6px;
    .lrc-progress-thumb { opacity: 1; transform: translate(-50%, -50%) scale(1); }
  }
}
.lrc-progress-fill {
  height: 100%;
  background: linear-gradient(90deg, #F08A60, #A275D8);
  border-radius: 2px;
  transition: width 0.1s linear;
}
.lrc-progress-thumb {
  position: absolute; top: 50%;
  width: 12px; height: 12px;
  border-radius: 50%;
  background: #FF8C38;
  transform: translate(-50%, -50%) scale(0.7);  /* ★ 默认可见 */
  opacity: 0.55;
  transition: opacity 0.16s ease, transform 0.16s ease;
  box-shadow: 0 0 8px rgba(255, 107, 53, 0.5);
}
.lrc-time-tooltip {
  position: absolute; bottom: 100%;
  transform: translateX(-50%);
  padding: 3px 8px; margin-bottom: 8px;
  background: rgba(20, 10, 40, 0.9);
  border: 1px solid rgba(255, 255, 255, 0.1);
  border-radius: 6px;
  font-size: 11px; color: #fff;
  white-space: nowrap; pointer-events: none;
  backdrop-filter: blur(8px); -webkit-backdrop-filter: blur(8px);
  font-variant-numeric: tabular-nums;
}

.lrc-controls {
  display: flex; align-items: center; justify-content: center; gap: 20px;
  padding: 16px 24px;
  border-top: 1px solid rgba(255, 255, 255, 0.05);
  flex-shrink: 0;
}
.lrc-ctrl-btn {
  color: #947BBC; display: flex; align-items: center; justify-content: center;
  width: 40px; height: 40px; border-radius: 50%;
  transition: background 0.15s ease, color 0.15s ease;
  &:hover { background: rgba(255, 255, 255, 0.08); color: #fff; }
}
.lrc-play-btn {
  width: 52px; height: 52px;
  background: linear-gradient(135deg, #F08A60, #A275D8);
  color: #fff; border-radius: 50%;
  &:hover { filter: brightness(1.1); }
}
.lrc-mode-btn { font-size: 14px; }
.lrc-fav-btn {
  &.liked {
    color: #f43f5e;
    svg { fill: #f43f5e; }
  }
}

.lyric-page-enter-active { transition: opacity 0.3s ease; }
.lyric-page-enter-active .lrc-body { transition: transform 0.3s cubic-bezier(0.22, 0.61, 0.36, 1); }
.lyric-page-leave-active { transition: opacity 0.25s ease; }
.lyric-page-leave-active .lrc-body { transition: transform 0.25s ease; }
.lyric-page-enter-from { opacity: 0; }
.lyric-page-enter-from .lrc-body { transform: translateY(100%); }
.lyric-page-leave-to { opacity: 0; }
.lyric-page-leave-to .lrc-body { transform: translateY(100%); }

[data-theme="light"] .lrc-bg { background: rgba(255, 253, 250, 0.98); }
[data-theme="light"] .lrc-body { background: rgba(255, 255, 255, 0.95); border-color: rgba(147, 51, 234, 0.08); }
[data-theme="light"] .lrc-close { color: #9333ea; }
[data-theme="light"] .lrc-close:hover { background: rgba(147, 51, 234, 0.1); }
[data-theme="light"] .lrc-song-name { color: #1a1320; }
[data-theme="light"] .lrc-song-artist { color: #5a5266; }
[data-theme="light"] .vinyl-disc { background: radial-gradient(circle, #fdf4ff 0%, #fae8ff 20%, #fdf4ff 40%, #fae8ff 60%, #fdf4ff 80%, #fae8ff 100%); box-shadow: 0 0 40px rgba(147, 51, 234, 0.2), 0 8px 30px rgba(0,0,0,0.06); }
[data-theme="light"] .vinyl-groove { border-color: rgba(28, 16, 50, 0.1); }
[data-theme="light"] .vinyl-center { background: #f0e6f6; border-color: rgba(28, 16, 50, 0.2); }
[data-theme="light"] .vinyl-arm { background: rgba(28, 16, 50, 0.2); }
[data-theme="light"] .vinyl-arm::after { background: rgba(28, 16, 50, 0.3); }
[data-theme="light"] .lrc-scroll::-webkit-scrollbar-thumb { background: rgba(28, 16, 50, 0.15); }
[data-theme="light"] .lrc-loading, [data-theme="light"] .lrc-empty { color: #8a8295; }
[data-theme="light"] .lrc-line { color: rgba(90, 82, 102, 0.4); }
[data-theme="light"] .lrc-line.passed { color: rgba(90, 82, 102, 0.4); }
[data-theme="light"] .lrc-line.active { color: #9333ea; text-shadow: 0 0 18px rgba(147, 51, 234, 0.4); }
[data-theme="light"] .lrc-time { color: #8a8295; }
[data-theme="light"] .lrc-progress-bar { background: rgba(28, 16, 50, 0.08); }
[data-theme="light"] .lrc-progress-thumb { background: #9333ea; box-shadow: 0 0 8px rgba(147, 51, 234, 0.5); }
[data-theme="light"] .lrc-time-tooltip { background: rgba(255, 255, 255, 0.95); border-color: rgba(28, 16, 50, 0.1); color: #1a1320; }
[data-theme="light"] .lrc-ctrl-btn { color: #5a5266; }
[data-theme="light"] .lrc-ctrl-btn:hover { background: rgba(147, 51, 234, 0.08); color: #9333ea; }
[data-theme="light"] .lrc-fav-btn.liked { color: #f43f5e; }
[data-theme="light"] .lrc-fav-btn.liked svg { fill: #f43f5e; }

.lrc-line-text { display: block; }
.lrc-line-translation { display: block; font-size: 12px; color: rgba(148, 123, 188, 0.6); margin-top: 2px; font-weight: normal; letter-spacing: normal; text-shadow: none; }
.lrc-line.active .lrc-line-translation { color: rgba(148, 123, 188, 0.8); }
[data-theme="light"] .lrc-line-translation { color: rgba(147, 51, 234, 0.5); }
[data-theme="light"] .lrc-line.active .lrc-line-translation { color: rgba(147, 51, 234, 0.7); }
</style>
