<script setup>
import { ref, onMounted, computed } from 'vue'
import { useRouter } from 'vue-router'
import { useAuthStore } from '@/store/auth'
import { usePlayerStore } from '@/store/player'
import { getRecentHistory } from '@/api/modules/history'
import { getPlaylists } from '@/api/modules/playlist'
import { getHomeFeed } from '@/api/modules/recommend'
import SongRow from '@/components/SongRow.vue'
import { NInput, NButton } from 'naive-ui'
import { List, Heart, Clock, Search, Music, Star } from 'lucide-vue-next'

const router = useRouter()
const auth = useAuthStore()
const player = usePlayerStore()

// 数据
const recentPlays = ref([])
const playlists = ref([])
const feedSections = ref([])        // 首页推荐 Section[]
const feedLoggedIn = ref(false)
const feedErrors = ref([])
const loading = ref(true)

// 快捷卡片
const quickCards = [
  { id: 'playlists', label: '我的歌单', title: '歌单库', sub: '管理你的音乐收藏', action: 'playlists', icon: 'list' },
  { id: 'likes',    label: '我喜欢的', title: '红心歌曲', sub: '你点赞过的所有歌曲', action: 'likes', icon: 'heart' },
  { id: 'history',  label: '播放历史', title: '最近播放', sub: '回顾你的听歌轨迹', action: 'history', icon: 'clock' },
  { id: 'search',   label: '发现音乐', title: '搜索歌曲', sub: '探索新的音乐世界', action: 'search', icon: 'search' }
]

// 搜索
const searchKeyword = ref('')
function doHomeSearch() {
  if (!searchKeyword.value.trim()) return
  router.push({ path: '/search', query: { q: searchKeyword.value.trim() } })
}

// 加载数据
onMounted(async () => {
  try {
    const [hist, pls, feed] = await Promise.allSettled([
      getRecentHistory(6),
      getPlaylists(),
      getHomeFeed()
    ])
    if (hist.status === 'fulfilled') recentPlays.value = (hist.value?.list || hist.value || []).slice(0, 6)
    if (pls.status === 'fulfilled') playlists.value = (pls.value?.list || pls.value || []).slice(0, 6)
    if (feed.status === 'fulfilled' && feed.value) {
      feedLoggedIn.value = !!feed.value.loggedIn
      feedErrors.value = feed.value.errors || []
      feedSections.value = feed.value.sections || []
    }
  } catch { /* ignore */ }
  finally { loading.value = false }
})

/** 从 feedSections 中按 type 提取 */
function feedSection(type) {
  return feedSections.value.find((s) => s.type === type) || null
}

const dailySection = computed(() => feedSection('dailySongs'))
const playlistSection = computed(() => feedSection('recommendPlaylists'))
const newSongSection = computed(() => feedSection('newSongs'))
const rankingSection = computed(() => feedSection('rankings'))

function handleCardClick(action) {
  router.push('/' + action)
}

/** 统一播放入口：兼容推荐歌曲（id 字段）→ player 所需 sourceId */
function playSong(song) {
  if (!song) return
  const normalized = { ...song }
  if (normalized.source === 'netease' && !normalized.sourceId && normalized.id) {
    normalized.sourceId = normalized.id
  }
  player.play(normalized)
}

/** 列表播放：点击某一首时，将该列表整体设为播放队列，从点击位置开始顺序播放（参考网易云） */
function playFromList(song, list, startIndex) {
  if (!Array.isArray(list) || list.length === 0) {
    playSong(song)
    return
  }
  // 统一规范化列表内所有歌曲的 sourceId
  const normalizedList = list.map((s) => {
    const n = { ...s }
    if (n.source === 'netease' && !n.sourceId && n.id) {
      n.sourceId = n.id
    }
    return n
  })
  const idx = Math.max(0, Math.min(startIndex, normalizedList.length - 1))
  player.setQueue(normalizedList, idx)
  player.play(normalizedList[idx])
}

const now = new Date()
const greeting = computed(() => {
  const h = now.getHours()
  if (h < 6) return '夜深了'
  if (h < 12) return '早上好'
  if (h < 18) return '下午好'
  return '晚上好'
})
</script>

<template>
  <div class="home">
    <!-- Hero 区域 -->
    <section class="home-hero">
      <div class="hero-content">
        <p class="hero-greeting" v-if="auth.isLoggedIn">
          {{ greeting }}，{{ auth.user?.nickname || auth.user?.username }}
        </p>
        <h1 class="hero-title gradient-text">SonicCoveradio</h1>
        <p class="hero-sub">沉浸式音乐体验 · 你的私人流媒体电台</p>
        <div class="hero-search">
          <n-input
            v-model:value="searchKeyword"
            placeholder="搜索歌曲、歌手、专辑..."
            size="large"
            round
            clearable
            @keyup.enter="doHomeSearch"
          >
            <template #suffix>
              <n-button type="primary" circle @click="doHomeSearch" class="search-btn">
                <Search :size="18" />
              </n-button>
            </template>
          </n-input>
        </div>
      </div>
      <div class="hero-visual">
        <div class="vinyl-disc">
          <div class="vinyl-groove" />
          <div class="vinyl-center" />
        </div>
        <div class="vinyl-sleeve" />
      </div>
    </section>

    <!-- 快捷卡片 -->
    <section class="home-cards">
      <div
        v-for="card in quickCards"
        :key="card.id"
        class="home-card frosted-card"
        @click="handleCardClick(card.action)"
      >
        <span class="card-icon">
          <List v-if="card.icon === 'list'" :size="24" />
          <Heart v-else-if="card.icon === 'heart'" :size="24" />
          <Clock v-else-if="card.icon === 'clock'" :size="24" />
          <Search v-else :size="24" />
        </span>
        <div class="card-info">
          <span class="card-label">{{ card.label }}</span>
          <span class="card-title">{{ card.title }}</span>
          <span class="card-sub">{{ card.sub }}</span>
        </div>
      </div>
    </section>

    <!-- 最近播放 + 歌单 双栏 -->
    <div class="home-grid" v-if="!loading">
      <!-- 每日推荐歌曲 -->
      <section class="home-section" v-if="dailySection">
        <div class="section-head">
          <h3 class="section-title">{{ dailySection.title || '每日推荐' }}</h3>
          <span class="section-subtitle">{{ dailySection.subtitle || '' }}</span>
        </div>
        <div class="section-list">
          <SongRow
            v-for="(song, i) in dailySection.songs.slice(0, 10)"
            :key="(song.musicId || song.id || i)"
            :song="song"
            :index="i + 1"
            @play="playFromList(song, dailySection.songs, i)"
          />
        </div>
      </section>

      <!-- 推荐歌单 -->
      <section class="home-section" v-if="playlistSection">
        <div class="section-head">
          <h3 class="section-title">{{ playlistSection.title || '推荐歌单' }}</h3>
          <span class="section-subtitle">{{ playlistSection.subtitle || '' }}</span>
        </div>
        <div class="playlist-grid">
          <div
            v-for="pl in playlistSection.playlists.slice(0, 6)"
            :key="pl.id"
            class="playlist-card frosted-card"
            @click="router.push('/playlist/' + pl.id)"
          >
            <div class="pl-cover">
              <img v-if="pl.cover" :src="pl.cover" alt="" />
              <span v-else class="pl-cover-fallback"><Music :size="28" opacity="0.5" /></span>
            </div>
            <div class="pl-info">
              <span class="pl-name">{{ pl.name }}</span>
              <span class="pl-count">{{ pl.trackCount || 0 }} 首</span>
            </div>
          </div>
        </div>
      </section>

      <!-- 新歌速递 -->
      <section class="home-section" v-if="newSongSection">
        <div class="section-head">
          <h3 class="section-title">{{ newSongSection.title || '新歌速递' }}</h3>
          <span class="section-subtitle">{{ newSongSection.subtitle || '' }}</span>
        </div>
        <div class="section-list">
          <SongRow
            v-for="(song, i) in newSongSection.songs.slice(0, 8)"
            :key="(song.musicId || song.id || i)"
            :song="song"
            :index="i + 1"
            @play="playFromList(song, newSongSection.songs, i)"
          />
        </div>
      </section>

      <!-- 排行榜 -->
      <section class="home-section" v-if="rankingSection">
        <div class="section-head">
          <h3 class="section-title">{{ rankingSection.title || '排行榜' }}</h3>
          <span class="section-subtitle">{{ rankingSection.subtitle || '' }}</span>
        </div>
        <div class="ranking-list">
          <div
            v-for="(rk, i) in rankingSection.rankings.slice(0, 6)"
            :key="rk.id"
            class="ranking-item frosted-card"
            @click="router.push('/playlist/' + rk.id + '?source=netease-toplist')"
          >
            <span class="rk-index" :class="'rank-' + (i + 1)">{{ i + 1 }}</span>
            <img v-if="rk.cover" :src="rk.cover" class="rk-cover" alt="" />
            <span v-else class="rk-cover-fallback"><Star :size="22" opacity="0.5" /></span>
            <div class="rk-info">
              <span class="rk-name">{{ rk.name }}</span>
              <span class="rk-count">{{ rk.trackCount || 0 }} 首</span>
            </div>
          </div>
        </div>
      </section>

      <!-- ===== 原有内容 ===== -->
      <!-- 最近播放 -->
      <section class="home-section" v-if="recentPlays.length">
        <div class="section-head">
          <h3 class="section-title">最近播放</h3>
          <router-link to="/history" class="section-more">查看全部 →</router-link>
        </div>
        <div class="section-list">
          <SongRow
            v-for="(song, i) in recentPlays"
            :key="(song.musicId || song.id || i)"
            :song="song"
            :index="i + 1"
            @play="playFromList(song, recentPlays, i)"
          />
        </div>
      </section>

      <!-- 我的歌单 -->
      <section class="home-section" v-if="playlists.length">
        <div class="section-head">
          <h3 class="section-title">我的歌单</h3>
          <router-link to="/playlists" class="section-more">查看全部 →</router-link>
        </div>
        <div class="playlist-grid">
          <div
            v-for="pl in playlists"
            :key="pl.id"
            class="playlist-card frosted-card"
            @click="router.push('/playlist/' + pl.id)"
          >
            <div class="pl-cover">
              <img v-if="pl.cover" :src="pl.cover" alt="" />
              <span v-else class="pl-cover-fallback"><Music :size="28" opacity="0.5" /></span>
            </div>
            <div class="pl-info">
              <span class="pl-name">{{ pl.name }}</span>
              <span class="pl-count">{{ pl.trackCount || pl.musicCount || 0 }} 首</span>
            </div>
          </div>
        </div>
      </section>
    </div>
    <!-- ★ P2修复：骨架屏替换通用 spinner，形状对齐最终布局 -->
    <div class="home-skeleton" v-else>
      <!-- Hero skeleton -->
      <div class="sk-hero">
        <div class="sk-line sk-w-sm shimmer" />
        <div class="sk-line sk-w-lg shimmer" />
        <div class="sk-line sk-w-md shimmer" />
        <div class="sk-search shimmer" />
      </div>
      <!-- Quick cards skeleton -->
      <div class="sk-cards">
        <div v-for="n in 4" :key="n" class="sk-card shimmer" />
      </div>
      <!-- Section skeletons -->
      <div class="sk-section">
        <div class="sk-line sk-w-sm shimmer" />
        <div v-for="n in 4" :key="'a'+n" class="sk-row shimmer" />
      </div>
      <div class="sk-section">
        <div class="sk-line sk-w-sm shimmer" />
        <div class="sk-grid">
          <div v-for="n in 6" :key="'b'+n" class="sk-tile shimmer" />
        </div>
      </div>
    </div>
  </div>
</template>

<style lang="scss" scoped>
.home {
  width: 100%;
  max-width: clamp(800px, 70vw, 1200px);
  margin: 0 auto;
  padding: clamp(32px, 4vw, 48px) clamp(24px, 3vw, 48px) clamp(24px, 3vw, 40px);
}

// ---------- Hero ----------
.home-hero {
  display: grid;
  grid-template-columns: minmax(300px, 1fr) minmax(180px, 1fr);
  gap: clamp(24px, 5vw, 56px);
  align-items: center;
  min-height: 200px;
  margin-bottom: clamp(28px, 4vw, 48px);

  @media (max-width: 768px) {
    grid-template-columns: 1fr;
    min-height: auto;
    .hero-visual { display: none; }
  }
}
.hero-greeting { font-size: clamp(13px, 1.5vw, 15px); color: var(--color-text-secondary); margin: 0 0 4px; }
.hero-title {
  font-family: var(--font-brand);
  font-size: clamp(32px, 5vw, 52px);
  font-weight: 800;
  letter-spacing: -1.5px;
  margin: 0;
  line-height: 1.15;
}
.hero-sub {
  font-size: clamp(14px, 1.8vw, 16px);
  color: var(--color-text-muted);
  margin: clamp(6px, 0.8vw, 10px) 0 clamp(16px, 2vw, 24px);
  line-height: 1.5;
}
.hero-search {
  width: 100%;
  max-width: clamp(320px, 40vw, 480px);
  :deep(.n-input) { --n-border-radius: 999px !important; }
}
.search-btn { background: var(--gradient-brand) !important; border: none !important; }

// 黑胶装饰
.hero-visual { position: relative; display: flex; justify-content: center; align-items: center; }
.vinyl-disc {
  width: clamp(160px, 25vw, 240px);
  height: clamp(160px, 25vw, 240px);
  border-radius: 50%;
  background: radial-gradient(circle at center, #1a1a22 18%, #222 20%, #111 40%, #0d0d0d 60%, #111 80%, #222 100%);
  display: flex; align-items: center; justify-content: center;
  box-shadow: 0 8px 32px rgba(0,0,0,0.4);
  animation: vinylSpin 8s linear infinite paused;
  [data-theme="light"] & { background: radial-gradient(circle at center, #e8e8ec 18%, #ddd 20%, #ccc 40%, #bbb 60%, #ccc 80%, #ddd 100%); }
}
.vinyl-groove {
  width: clamp(112px, 17.5vw, 168px);
  height: clamp(112px, 17.5vw, 168px);
  border-radius: 50%;
  border: 1px solid rgba(255,255,255,0.06);
}
.vinyl-center {
  width: 22px; height: 22px; border-radius: 50%;
  background: linear-gradient(135deg, #FF6B35, #A855F7);
  box-shadow: 0 0 12px rgba(168,85,247,0.5);
}
/* ★ Hero 黑胶增强：品牌光晕脉冲 */
.vinyl-disc {
  box-shadow:
    0 8px 32px rgba(0,0,0,0.4),
    0 0 60px rgba(168,85,247,0.12),
    0 0 120px rgba(255,107,53,0.06);
  animation: vinylSpin 8s linear infinite paused, vinylGlow 4s ease-in-out infinite;
  [data-theme="light"] & { box-shadow: 0 8px 32px rgba(0,0,0,0.1), 0 0 60px rgba(147,51,234,0.1); }
}
@keyframes vinylSpin { to { transform: rotate(360deg); } }
@keyframes vinylGlow {
  0%, 100% { box-shadow: 0 8px 32px rgba(0,0,0,0.4), 0 0 60px rgba(168,85,247,0.08), 0 0 120px rgba(255,107,53,0.04); }
  50% { box-shadow: 0 8px 32px rgba(0,0,0,0.4), 0 0 80px rgba(168,85,247,0.18), 0 0 140px rgba(255,107,53,0.10); }
}

// ---------- 快捷卡片 ----------
.home-cards {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(clamp(160px, 20vw, 200px), 1fr));
  gap: clamp(12px, 1.5vw, 20px);
  margin-bottom: clamp(28px, 4vw, 48px);
}
.home-card {
  display: flex;
  align-items: center;
  gap: clamp(12px, 1.5vw, 18px);
  padding: clamp(14px, 2vw, 22px) clamp(16px, 2vw, 24px);
  cursor: pointer;
  transition: transform 0.25s ease, box-shadow 0.25s ease, background 0.25s ease;
  // ★ 更圆润、更明亮的 iOS 玻璃卡片
  border-radius: 24px;
  background: linear-gradient(135deg, rgba(255,255,255,0.78) 0%, rgba(255,255,255,0.42) 100%);
  border: 1px solid rgba(255,255,255,0.72);
  backdrop-filter: blur(28px) saturate(240%);
  -webkit-backdrop-filter: blur(28px) saturate(240%);
  box-shadow:
    0 10px 40px rgba(31, 38, 135, 0.10),
    inset 0 1px 0 rgba(255,255,255,0.85),
    inset 0 -1px 0 rgba(255,255,255,0.25);
  [data-theme='dark'] & {
    background: linear-gradient(135deg, rgba(255,255,255,0.14) 0%, rgba(255,255,255,0.05) 100%);
    border-color: rgba(255,255,255,0.14);
    box-shadow:
      0 10px 40px rgba(0,0,0,0.35),
      inset 0 1px 0 rgba(255,255,255,0.12),
      inset 0 -1px 0 rgba(255,255,255,0.04);
  }
  &:hover {
    transform: translateY(-4px) scale(1.01);
    background: linear-gradient(135deg, rgba(255,255,255,0.88) 0%, rgba(255,255,255,0.50) 100%);
    box-shadow:
      0 16px 48px rgba(31, 38, 135, 0.14),
      inset 0 1px 0 rgba(255,255,255,0.95),
      inset 0 -1px 0 rgba(255,255,255,0.30);
    [data-theme='dark'] & {
      background: linear-gradient(135deg, rgba(255,255,255,0.18) 0%, rgba(255,255,255,0.07) 100%);
    }
  }
}
.card-icon { font-size: clamp(22px, 3vw, 32px); flex-shrink: 0; }
.card-info { display: flex; flex-direction: column; gap: 2px; min-width: 0; }
.card-label { font-size: 12px; color: var(--color-text-muted); font-weight: 500; }
.card-title { font-size: clamp(14px, 1.6vw, 16px); font-weight: 600; color: var(--color-text-primary); }
.card-sub { font-size: 12px; color: var(--color-text-muted); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }

// ---------- 双栏 ----------
.home-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(360px, 1fr));
  gap: clamp(20px, 3vw, 40px);
}
.home-section {
  background: rgba(40, 40, 48, 0.45);
  backdrop-filter: blur(20px) saturate(180%);
  -webkit-backdrop-filter: blur(20px) saturate(180%);
  border-radius: clamp(16px, 2vw, 24px);
  border: 1px solid rgba(255, 255, 255, 0.08);
  box-shadow: 0 6px 24px rgba(0, 0, 0, 0.22);
  padding: clamp(20px, 2.5vw, 28px);
}
.section-head {
  display: flex; justify-content: space-between; align-items: center;
  margin-bottom: clamp(12px, 1.5vw, 18px);
}
.section-title {
  font-family: var(--font-brand);
  font-size: clamp(14px, 1.8vw, 18px); font-weight: 700; color: var(--color-text-primary); margin: 0;
}
.section-more { font-size: 12px; color: var(--color-primary); text-decoration: none; &:hover { text-decoration: underline; } }
.section-subtitle { font-size: 12px; color: var(--color-text-muted); margin-left: auto; }
.section-list { display: flex; flex-direction: column; }

// 排行榜列表
.ranking-list { display: flex; flex-direction: column; gap: clamp(4px, 0.5vw, 8px); }
.ranking-item {
  display: flex; align-items: center; gap: clamp(8px, 1vw, 14px);
  padding: clamp(8px, 1vw, 12px); border-radius: var(--radius-md);
  cursor: pointer; transition: background 0.15s ease;
  &:hover { background: rgba(255,255,255,0.06); }
}
.rk-index {
  width: 24px; height: 24px; display: flex; align-items: center; justify-content: center;
  font-size: 13px; font-weight: 700; color: var(--color-text-muted); flex-shrink: 0; border-radius: 6px;
  &.rank-1 { background: linear-gradient(135deg, #fbbf24, #f59e0b); color: #fff; box-shadow: 0 2px 8px rgba(251,191,36,0.35); }
  &.rank-2 { background: linear-gradient(135deg, #94a3b8, #64748b); color: #fff; box-shadow: 0 2px 6px rgba(148,163,184,0.30); }
  &.rank-3 { background: linear-gradient(135deg, #d97706, #b45309); color: #fff; box-shadow: 0 2px 6px rgba(217,119,6,0.25); }
}
.rk-cover { width: 36px; height: 36px; border-radius: 6px; object-fit: cover; flex-shrink: 0; }
.rk-cover-fallback { width: 36px; height: 36px; border-radius: 6px; background: linear-gradient(135deg, rgba(255,107,53,0.25), rgba(168,85,247,0.25)); display: flex; align-items: center; justify-content: center; color: var(--accent); flex-shrink: 0; }
.rk-info { display: flex; flex-direction: column; gap: 2px; min-width: 0; }
.rk-name { font-size: 13px; font-weight: 600; color: var(--color-text-primary); white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.rk-count { font-size: 11px; color: var(--color-text-muted); }

// 歌单卡片
.playlist-grid {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(clamp(80px, 25%, 120px), 1fr));
  gap: clamp(8px, 1vw, 16px);
}
.playlist-card {
  cursor: pointer; padding: clamp(8px, 1vw, 12px); border-radius: var(--radius-md);
  transition: transform 0.16s ease;
  &:hover { transform: scale(1.03); }
}
.pl-cover {
  width: 100%; aspect-ratio: 1; border-radius: var(--radius-md);
  background: linear-gradient(135deg, rgba(255,107,53,0.2), rgba(168,85,247,0.2));
  display: flex; align-items: center; justify-content: center; overflow: hidden;
  margin-bottom: clamp(6px, 0.8vw, 10px);
  img { width: 100%; height: 100%; object-fit: cover; }
}
.pl-cover-fallback { color: var(--accent); }
.pl-name { font-size: clamp(12px, 1.4vw, 14px); font-weight: 600; color: var(--color-text-primary); display: block; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.pl-count { font-size: clamp(10px, 1.2vw, 12px); color: var(--color-text-muted); }

// ★ P2修复：骨架屏（对齐最终布局形状，替代通用 spinner）
.home-skeleton {
  display: flex; flex-direction: column; gap: clamp(20px, 3vw, 40px);
}
.sk-hero {
  display: flex; flex-direction: column; gap: 12px; padding-bottom: 8px;
}
.sk-search {
  width: 100%; max-width: 480px; height: 44px; border-radius: 999px;
}
.sk-cards {
  display: grid;
  grid-template-columns: repeat(auto-fit, minmax(clamp(160px, 20vw, 200px), 1fr));
  gap: clamp(12px, 1.5vw, 20px);
}
.sk-card { height: 88px; border-radius: 24px; }
.sk-section {
  display: flex; flex-direction: column; gap: 12px;
  padding: clamp(20px, 2.5vw, 28px); border-radius: clamp(16px, 2vw, 24px);
  > :first-child { margin-bottom: 4px; }
}
.sk-row { height: 48px; border-radius: var(--radius-md); }
.sk-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(100px, 1fr)); gap: 12px; }
.sk-tile { aspect-ratio: 1; border-radius: var(--radius-md); }

.sk-line { height: 16px; border-radius: var(--radius-sm); }
.sk-w-sm { width: 30%; }
.sk-w-md { width: 55%; }
.sk-w-lg { width: 70%; }

// 脉动微光效果
@keyframes vm-shimmer {
  0% { opacity: 0.35; }
  50% { opacity: 0.55; }
  100% { opacity: 0.35; }
}
.shimmer {
  background: var(--surface-strong);
  animation: vm-shimmer 1.6s ease-in-out infinite;
}

// ★ 原 spinner 样式移除
.home-loading { display: none; }

// 响应式
@media (max-width: 480px) {
  .home { padding: 24px var(--space-sm) 20px; }
}
</style>
