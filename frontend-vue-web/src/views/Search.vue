<script setup>
import { ref, watch, onMounted } from 'vue'
import { search as searchApi, getHotSearch, getSuggestions, getSearchHistory, clearSearchHistory } from '@/api/modules/search'
import { usePlayerStore } from '@/store/player'
import SongRow from '@/components/SongRow.vue'
import { NInput, NSpin, NPagination } from 'naive-ui'
import { Search } from 'lucide-vue-next'

const player = usePlayerStore()

const keywords = ref('')
const loading = ref(false)
const results = ref([])
const total = ref(0)
const page = ref(1)
const pageSize = 20
const hasSearched = ref(false)
const hotList = ref([])
const searchHistory = ref([])
const showSuggestions = ref(false)
const suggestions = ref([])
let timer = null
let suggestTimer = null

function debounceSearch() {
  clearTimeout(timer)
  timer = setTimeout(() => { page.value = 1; doSearch() }, 350)
}

function debounceSuggest() {
  clearTimeout(suggestTimer)
  suggestTimer = setTimeout(() => {
    if (keywords.value.trim().length >= 2) {
      fetchSuggestions()
    } else {
      suggestions.value = []
      showSuggestions.value = false
    }
  }, 200)
}

/** 搜索联想词：使用真实 suggest API（网易云联想词） */
async function fetchSuggestions() {
  try {
    const data = await getSuggestions(keywords.value.trim())
    // 联想词返回：{ order: [{keyword, ...}], albums: [...], artists: [...] }
    const orders = data?.order || []
    // 将联想词转为前端可展示的结构
    suggestions.value = orders.map((item, i) => ({
      keyword: item.keyword || item,
      name: item.keyword || item,
      index: i,
    }))
    showSuggestions.value = suggestions.value.length > 0
  } catch {
    suggestions.value = []
  }
}

async function doSearch() {
    if (!keywords.value.trim()) { results.value = []; total.value = 0; hasSearched.value = false; return }
    loading.value = true
    try {
      const data = await searchApi({ keywords: keywords.value.trim(), page: page.value, size: pageSize })
      results.value = data.list || []
      total.value = data.total || 0
      hasSearched.value = true
      // 后端 /search 接口已自动记录搜索历史
    } catch (e) {
      console.error('search failed:', e)
      results.value = []
      total.value = 0
    } finally { loading.value = false; showSuggestions.value = false }
  }

/** 搜索历史已由后端 /search 接口自动记录，不再手动 localStorage 操作 */
async function loadHistory() {
  try {
    const data = await getSearchHistory(30)
    searchHistory.value = data || []
  } catch { searchHistory.value = [] }
}

async function clearHistory() {
  try {
    await clearSearchHistory()
    searchHistory.value = []
  } catch { /* ignore */ }
}

function searchByHistory(keyword) {
  keywords.value = keyword
  doSearch()
}

async function loadHotSearch() {
  try {
    const data = await getHotSearch()
    hotList.value = data || []
  } catch {
    hotList.value = [
      { keyword: '热门歌曲', count: 10000 },
      { keyword: '周杰伦', count: 8500 },
      { keyword: '林俊杰', count: 7200 },
      { keyword: '新歌推荐', count: 6000 },
      { keyword: '华语流行', count: 5500 },
      { keyword: '英文歌曲', count: 4800 },
      { keyword: '轻音乐', count: 3500 },
      { keyword: '民谣', count: 3200 }
    ]
  }
}

watch(page, doSearch)
watch(keywords, () => {
  if (keywords.value) {
    debounceSearch()
    debounceSuggest()
  } else {
    showSuggestions.value = false
    suggestions.value = []
  }
})

const inputRef = ref(null)
onMounted(() => {
  inputRef.value?.$el?.querySelector('input')?.focus()
  loadHistory()
  loadHotSearch()
})

let hideSuggestionsTimer = null

function hideSuggestionsDelayed() {
  clearTimeout(hideSuggestionsTimer)
  hideSuggestionsTimer = setTimeout(() => { showSuggestions.value = false }, 200)
}

function handlePlay(song, list = results.value) {
  if (!Array.isArray(list) || list.length === 0) {
    const normalized = { ...song }
    if (normalized.source === 'netease' && !normalized.sourceId && normalized.id) {
      normalized.sourceId = normalized.id
    }
    player.play(normalized)
    return
  }
  const normalizedList = list.map((s) => {
    const n = { ...s }
    if (n.source === 'netease' && !n.sourceId && n.id) {
      n.sourceId = n.id
    }
    return n
  })
  const idx = normalizedList.findIndex(s => {
    if (song.source === 'netease') {
      const songSourceId = song.sourceId || song.id
      return s.source === 'netease' && s.sourceId === songSourceId
    }
    return s.musicId === song.musicId
  })
  const playIdx = Math.max(0, idx >= 0 ? idx : 0)
  player.setQueue(normalizedList, playIdx)
  player.play(normalizedList[playIdx])
}
</script>

<template>
  <div class="search-page">
    <div class="search-bar-wrap">
      <div class="search-bar">
        <n-input 
          ref="inputRef" 
          v-model:value="keywords" 
          placeholder="搜索歌曲、歌手..." 
          size="large" 
          round 
          clearable 
          @keyup.enter="doSearch"
          @blur="hideSuggestionsDelayed"
          @focus="keywords && fetchSuggestions()"
        >
          <template #prefix>
            <Search :size="18" opacity="0.4" />
          </template>
        </n-input>
      </div>

      <div v-if="showSuggestions" class="search-suggestions">
        <div v-for="item in suggestions" :key="item.keyword" class="suggest-item" @click="keywords = item.keyword; doSearch()">
          <span class="suggest-icon">🔍</span>
          <div class="suggest-info">
            <div class="suggest-name">{{ item.name }}</div>
          </div>
        </div>
      </div>
    </div>

    <div class="search-content">
      <div v-if="loading" class="state-wrap"><n-spin size="medium" /></div>
      
      <div v-else-if="!hasSearched" class="search-home">
        <div v-if="searchHistory.length > 0" class="search-section">
          <div class="section-header">
            <span class="section-title">搜索历史</span>
            <button class="section-clear" @click="clearHistory">清空</button>
          </div>
          <div class="search-chips">
            <button v-for="kw in searchHistory" :key="kw" class="search-chip" @click="searchByHistory(kw)">
              {{ kw }}
            </button>
          </div>
        </div>

        <div class="search-section">
          <div class="section-header">
            <span class="section-title">热门搜索</span>
          </div>
          <div class="hot-list">
            <div v-for="(item, i) in hotList" :key="i" class="hot-item" @click="searchByHistory(item.keyword)">
              <span class="hot-rank" :class="{ top: i < 3 }">{{ i + 1 }}</span>
              <span class="hot-keyword">{{ item.keyword }}</span>
              <span class="hot-count">{{ (item.count / 1000).toFixed(0) }}k</span>
            </div>
          </div>
        </div>
      </div>

      <div v-else-if="results.length === 0" class="state-wrap">
        <div class="state-icon"><Search :size="48" opacity="0.2" /></div>
        <p class="state-text">没有找到相关歌曲</p>
        <p class="state-hint">试试其他关键词</p>
      </div>

      <template v-else>
        <div class="search-result-header">
          <span class="result-count">找到 {{ total }} 首歌曲</span>
        </div>
        <div v-for="(song, i) in results" :key="song.musicId" class="song-row-wrap">
          <SongRow :song="song" :index="(page - 1) * pageSize + i" @play="handlePlay" />
        </div>
        <div v-if="total > pageSize" class="pagination-wrap">
          <n-pagination v-model:page="page" :page-size="pageSize" :item-count="total" :page-slot="5" />
        </div>
      </template>
    </div>
  </div>
</template>

<style lang="scss" scoped>
.search-page {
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

.search-bar-wrap { position: relative; }
.search-bar { margin-bottom: clamp(20px, 2.5vw, 32px); }

.search-suggestions {
  position: absolute;
  top: calc(100% + 8px);
  left: 0;
  right: 0;
  background: rgba(30, 30, 40, 0.95);
  backdrop-filter: blur(20px);
  -webkit-backdrop-filter: blur(20px);
  border-radius: 12px;
  border: 1px solid rgba(255, 255, 255, 0.08);
  box-shadow: 0 8px 32px rgba(0, 0, 0, 0.3);
  max-height: 320px;
  overflow-y: auto;
  z-index: 100;
}

.suggest-item {
  display: flex; align-items: center; gap: 12px;
  padding: 12px 16px;
  cursor: pointer;
  transition: background 0.15s ease;
  &:hover { background: rgba(255, 255, 255, 0.05); }
}

.suggest-cover {
  width: 40px; height: 40px; border-radius: 6px; overflow: hidden; flex-shrink: 0;
}
.suggest-cover img { width: 100%; height: 100%; object-fit: cover; }
.suggest-cover-ph {
  width: 100%; height: 100%;
  background: linear-gradient(135deg, #F08A60, #A275D8);
}

.suggest-info { flex: 1; min-width: 0; }
.suggest-name { font-size: 14px; color: #fff; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.suggest-artist { font-size: 12px; color: #947BBC; margin-top: 2px; }

.search-content { min-height: 200px; }

.search-home { display: flex; flex-direction: column; gap: clamp(24px, 3vw, 32px); }

.search-section {
  .section-header {
    display: flex; align-items: center; justify-content: space-between;
    margin-bottom: 14px;
  }
  .section-title { font-size: 14px; color: #947BBC; font-weight: 600; }
  .section-clear {
    font-size: 12px; color: #6b6478;
    padding: 4px 10px; border-radius: 6px;
    transition: all 0.15s ease;
    &:hover { color: #fff; background: rgba(255, 255, 255, 0.08); }
  }
}

.search-chips {
  display: flex; flex-wrap: wrap; gap: 8px;
}

.search-chip {
  padding: 8px 16px;
  background: rgba(255, 255, 255, 0.06);
  border-radius: 20px;
  font-size: 13px; color: #c4bfd0;
  transition: all 0.15s ease;
  &:hover {
    background: rgba(255, 140, 56, 0.2);
    color: #FF8C38;
  }
}

.hot-list {
  display: flex; flex-wrap: wrap;
}

.hot-item {
  display: flex; align-items: center; gap: 8px;
  width: 50%; padding: 10px 0;
  cursor: pointer;
  transition: opacity 0.15s ease;
  &:hover { opacity: 0.7; }
}

.hot-rank {
  font-size: 14px; font-weight: 700; width: 20px; text-align: center;
  color: #6b6478;
  &.top:nth-child(1) { color: #f43f5e; }
  &.top:nth-child(2) { color: #f97316; }
  &.top:nth-child(3) { color: #fbbf24; }
}

.hot-keyword { flex: 1; font-size: 13px; color: #c4bfd0; }
.hot-count { font-size: 11px; color: #6b6478; }

.state-wrap { 
  display: flex; flex-direction: column; align-items: center; justify-content: center; 
  padding: clamp(48px, 8vw, 80px) 0; gap: var(--space-md); 
}
.state-text { color: var(--color-text-muted); font-size: clamp(13px, 1.5vw, 15px); }
.state-hint { color: #6b6478; font-size: 12px; }

.search-result-header {
  display: flex; align-items: center;
  padding: 0 0 16px;
  border-bottom: 1px solid rgba(255, 255, 255, 0.06);
  margin-bottom: 16px;
}

.result-count { font-size: 13px; color: #947BBC; }

.song-row-wrap { display: flex; align-items: center; }
.song-row-wrap > :first-child { flex: 1; }

.pagination-wrap { display: flex; justify-content: center; margin-top: clamp(20px, 2.5vw, 32px); }
</style>