<script setup>
import { ref, onMounted, computed } from 'vue'
import { useRouter, useRoute } from 'vue-router'
import { usePlayerStore } from '@/store/player'
import { getPlaylistDetail, removeTrack } from '@/api/modules/playlist'
import { getToplistDetail } from '@/api/modules/recommend'
import { triggerSync, getSyncLatest } from '@/api/modules/netease'
import SongRow from '@/components/SongRow.vue'
import { NSpin, NButton, NInput } from 'naive-ui'

const router = useRouter()
const route = useRoute()
const player = usePlayerStore()

const playlist = ref(null)
const loading = ref(true)
const loadError = ref('')
const tracks = ref([])
const syncing = ref(false)
const syncMsg = ref('')

// 分批渲染（参考 Mineradio PLAYLIST_DETAIL_INITIAL_RENDER，避免大批量一次性渲染卡顿）
const RENDER_BATCH = 50
const renderLimit = ref(RENDER_BATCH)
const hasMore = computed(() => renderLimit.value < filteredTracks.value.length)

// 歌单内搜索
const filterKeyword = ref('')
const filteredTracks = computed(() => {
  const kw = filterKeyword.value.trim().toLowerCase()
  if (!kw) return tracks.value
  return tracks.value.filter(t =>
    (t.name || '').toLowerCase().includes(kw) ||
    (t.artist || '').toLowerCase().includes(kw)
  )
})
const visibleTracks = computed(() => filteredTracks.value.slice(0, renderLimit.value))

onMounted(() => load())

function normalizeToplistTrack(raw) {
  const t = raw || {}
  const id = t.id || t.sourceId
  return {
    ...t,
    source: 'netease',
    musicId: id,
    sourceId: String(id),
  }
}

async function load() {
  loading.value = true
  loadError.value = ''
  tracks.value = []
  playlist.value = null
  try {
    const isToplist = route.query.source === 'netease-toplist'
    if (isToplist) {
      const data = await getToplistDetail(route.params.id)
      playlist.value = {
        id: route.params.id,
        name: data?.name || '排行榜',
        cover: data?.cover || '',
        description: data?.description || '',
        trackCount: data?.trackCount || 0,
        source: 'netease',
      }
      tracks.value = (data?.tracks || []).map(normalizeToplistTrack)
    } else {
      const data = await getPlaylistDetail(route.params.id)
      playlist.value = data
      tracks.value = data?.tracks || []
      // 网易云歌单且曲目为空 → 提示用户同步
      if (!tracks.value.length && data?.source === 'netease') {
        syncMsg.value = '此歌单尚未同步曲目，可点击下方按钮触发同步，或等待后台自动同步'
      }
    }
    renderLimit.value = RENDER_BATCH
  } catch (e) {
    console.error('[PlaylistDetail] load failed:', e)
    loadError.value = e.message || '加载失败'
  } finally {
    loading.value = false
  }
}

function loadMore() {
  renderLimit.value = Math.min(renderLimit.value + RENDER_BATCH, tracks.value.length)
}

// 重新同步歌单曲目
async function doResync() {
  syncing.value = true
  syncMsg.value = '正在触发同步...'
  try {
    await triggerSync()
    syncMsg.value = '同步已启动，正在拉取曲目...（请稍候）'
    // 轮询最多 2 分钟
    for (let i = 0; i < 60; i++) {
      await new Promise(r => setTimeout(r, 2000))
      try {
        const status = await getSyncLatest()
        if (status?.status === 'success') {
          syncMsg.value = `同步完成！成功 ${status.successCount || 0} 首`
          // 重新加载详情
          await load()
          break
        } else if (status?.status === 'failed') {
          syncMsg.value = `同步失败：${status.errorMsg || '未知错误'}`
          break
        } else {
          syncMsg.value = `同步中... 已完成 ${status.successCount || 0} 首`
        }
      } catch { /* poll error, continue */ }
    }
  } catch (e) {
    syncMsg.value = `同步触发失败：${e.message || '请确认已绑定网易云账号'}`
  } finally {
    syncing.value = false
    setTimeout(() => { if (!tracks.value.length) syncMsg.value = '同步可能仍在后台继续，请稍后刷新' }, 5000)
  }
}

// 单曲播放：整单入队并定位到点击索引，实现自动续播
function playSong(song) {
  const idx = tracks.value.findIndex(t => t.musicId === song.musicId)
  player.setQueue(tracks.value, idx >= 0 ? idx : 0)
  player.play(song)
}

function playAll() {
  if (tracks.value.length > 0) {
    player.setQueue(tracks.value, 0)
    player.play(tracks.value[0])
  }
}

async function doRemove(musicId) {
  try {
    await removeTrack(route.params.id, musicId)
    tracks.value = tracks.value.filter(t => t.musicId !== musicId)
  } catch (e) { console.error(e) }
}

const isCurrent = (song) => player.current?.musicId === song.musicId
const sourceText = (src) => src === 'netease' ? '网易云同步' : '本地创建'
const isToplist = computed(() => route.query.source === 'netease-toplist')
</script>

<template>
  <div class="p-detail">
    <n-spin v-if="loading" style="display:flex;justify-content:center;padding:60px" />

    <div v-else-if="loadError" class="empty">
      <p class="empty-text">{{ loadError }}</p>
      <n-button size="small" @click="load">重试</n-button>
    </div>

    <template v-else-if="playlist">
      <!-- 头部 -->
      <div class="header frosted-card">
        <div class="cover-wrap">
          <img v-if="playlist.cover" :src="playlist.cover" class="cover" alt="" />
          <div v-else class="cover-ph gradient-text">{{ playlist.name?.charAt(0) }}</div>
        </div>
        <div class="info">
          <div class="title-row">
            <h2 class="name gradient-text">{{ playlist.name }}</h2>
            <span class="source-badge" :class="playlist.source">{{ sourceText(playlist.source) }}</span>
          </div>
          <p class="meta">{{ playlist.trackCount || tracks.length || 0 }} 首</p>
          <p v-if="playlist.description" class="desc">{{ playlist.description }}</p>
          <div class="actions">
            <n-button type="primary" size="small" round @click="playAll" :disabled="!tracks.length">
              <svg width="14" height="14" viewBox="0 0 24 24" fill="currentColor" style="margin-right:4px"><polygon points="6,3 20,12 6,21"/></svg>
              播放全部
            </n-button>
            <n-button size="small" quaternary @click="router.push('/playlists')">返回歌单</n-button>
            <n-button v-if="playlist.source === 'netease' && !isToplist" size="small" @click="doResync" :loading="syncing" style="margin-left:auto">同步曲目</n-button>
          </div>
        </div>
      </div>

      <!-- 同步提示条 -->
      <div v-if="syncMsg && !tracks.length" class="sync-hint">{{ syncMsg }}</div>

      <!-- 空态 -->
      <div v-if="!tracks.length" class="empty">
        <p class="empty-text">此歌单暂无曲目</p>
        <p v-if="playlist.source === 'netease' && !isToplist" class="empty-sub">
          网易云同步歌单尚未完成同步，可点击上方「同步曲目」按钮立即触发同步
        </p>
        <n-button v-if="playlist.source === 'netease' && !isToplist" type="primary" size="small" @click="doResync" :loading="syncing">立即同步</n-button>
      </div>

      <!-- 歌单内搜索 + 歌曲列表 -->
      <template v-if="tracks.length">
        <div class="filter-bar">
          <n-input
            v-model:value="filterKeyword"
            placeholder="搜索歌单内歌曲..."
            size="small"
            round
            clearable
          >
            <template #prefix>
              <svg width="14" height="14" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" style="opacity:0.4"><circle cx="11" cy="11" r="8"/><line x1="21" y1="21" x2="16.65" y2="16.65"/></svg>
            </template>
          </n-input>
          <span v-if="filterKeyword" class="filter-count">{{ filteredTracks.length }} / {{ tracks.length }} 首</span>
        </div>

        <!-- 歌曲列表（分批渲染，复用 SongRow 带封面/播放浮层/来源标签/VIP标识） -->
        <div class="tracks">
          <SongRow
          v-for="(song, idx) in visibleTracks"
          :key="song.musicId"
          :song="song"
          :index="idx"
          :class="{ active: isCurrent(song) }"
          @play="playSong"
        >
          <template #action>
            <button
              v-if="playlist.source !== 'netease'"
              class="row-del"
              title="移除"
              @click.stop="doRemove(song.musicId)"
            >✕</button>
          </template>
        </SongRow>

        <div v-if="hasMore" class="load-more-wrap">
          <n-button size="small" quaternary round @click="loadMore">
            加载更多 {{ renderLimit }}/{{ tracks.length }}
          </n-button>
        </div>
        <div v-else-if="tracks.length > RENDER_BATCH" class="all-loaded">
          已显示全部 {{ tracks.length }} 首
        </div>
      </div>
      </template>
    </template>

    <div v-else class="empty">
      <p class="empty-text">歌单不存在或加载失败</p>
      <n-button size="small" @click="router.push('/playlists')">返回歌单列表</n-button>
    </div>
  </div>
</template>

<style lang="scss" scoped>
.p-detail {
  width: 100%;
  max-width: clamp(500px, 60vw, 800px);
  margin: 0 auto;
  padding: clamp(20px, 2.5vw, 32px) clamp(20px, 3vw, 40px);
}

/* 头部 */
.header {
  display: flex;
  gap: clamp(16px, 2.5vw, 28px);
  padding: clamp(20px, 2.5vw, 28px);
  margin-bottom: clamp(20px, 2.5vw, 28px);
  border-radius: clamp(16px, 2vw, 24px);
  background: rgba(40, 40, 48, 0.45);
  backdrop-filter: blur(20px) saturate(180%);
  -webkit-backdrop-filter: blur(20px) saturate(180%);
  border: 1px solid rgba(255, 255, 255, 0.08);
  box-shadow: 0 6px 24px rgba(0, 0, 0, 0.22);
}
.cover-wrap {
  width: clamp(120px, 20vw, 180px);
  height: clamp(120px, 20vw, 180px);
  border-radius: clamp(10px, 1.4vw, 16px);
  overflow: hidden;
  flex-shrink: 0;
}
.cover { width: 100%; height: 100%; object-fit: cover; }
.cover-ph {
  width: 100%; height: 100%;
  display: flex; align-items: center; justify-content: center;
  background: var(--surface-strong);  /* cover fallback */
  font-size: clamp(36px, 5vw, 56px);
  font-weight: 700;
}
.info { display: flex; flex-direction: column; gap: 4px; min-width: 0; flex: 1; }
.title-row { display: flex; align-items: center; gap: clamp(8px, 1vw, 12px); flex-wrap: wrap; }
.name {
  font-family: var(--font-brand);
  font-size: clamp(18px, 2.5vw, 26px);
  margin: 0;
}
.source-badge {
  font-size: clamp(10px, 1.1vw, 12px);
  padding: clamp(2px, 0.3vw, 4px) clamp(6px, 0.8vw, 10px);
  border-radius: var(--radius-full);
  font-weight: 600;
  color: #fff;
  &.netease { background: rgba(226,65,65,0.85); }
  &.local { background: rgba(162,117,216,0.85); }
}
.meta { font-size: clamp(11px, 1.3vw, 13px); color: var(--color-text-muted); margin: 0; }
.desc { font-size: clamp(12px, 1.4vw, 14px); color: var(--color-text-secondary); max-height: 60px; overflow: hidden; margin: 0; }
.actions { display: flex; gap: clamp(6px, 0.8vw, 10px); margin-top: clamp(6px, 0.8vw, 10px); align-items: center; }

/* 同步提示 */
.sync-hint {
  text-align: center;
  padding: clamp(6px, 0.8vw, 10px) clamp(12px, 1.5vw, 20px);
  margin-bottom: clamp(10px, 1.2vw, 14px);
  border-radius: var(--radius-sm);
  background: rgba(162,117,216,0.1);
  color: var(--color-text-secondary);
  font-size: clamp(12px, 1.4vw, 14px);
}

/* 空态 */
.empty {
  padding: clamp(60px, 10vw, 100px);
  text-align: center;
  display: flex; flex-direction: column; align-items: center;
  gap: clamp(10px, 1.2vw, 14px);
}
.empty-text { color: var(--color-text-muted); margin-bottom: 8px; }
.empty-sub { font-size: clamp(11px, 1.3vw, 13px); color: var(--color-text-muted); opacity: 0.7; max-width: 400px; line-height: 1.5; }

/* 列表 */
.tracks {
  display: flex;
  flex-direction: column;
  gap: 2px;
  background: rgba(40, 40, 48, 0.45);
  backdrop-filter: blur(20px) saturate(180%);
  -webkit-backdrop-filter: blur(20px) saturate(180%);
  border-radius: clamp(16px, 2vw, 24px);
  border: 1px solid rgba(255, 255, 255, 0.08);
  box-shadow: 0 6px 24px rgba(0, 0, 0, 0.22);
  overflow: hidden;
}
.row-del {
  font-size: clamp(11px, 1.2vw, 13px);
  color: var(--color-text-muted);
  opacity: 0.4;
  transition: opacity var(--transition-fast), color var(--transition-fast);
  background: none; border: none; cursor: pointer;
  padding: 4px 8px; flex-shrink: 0;
  &:hover { opacity: 1; color: #f43f5e; }
}
.load-more-wrap { display: flex; justify-content: center; padding: clamp(16px, 2vw, 24px) 0; }
.all-loaded { text-align: center; padding: clamp(16px, 2vw, 24px) 0; font-size: clamp(11px, 1.3vw, 13px); color: var(--color-text-muted); }
</style>
