<template>
  <view class="page">
    <view class="search-header">
      <view class="search-box">
        <text class="search-icon">🔍</text>
        <input 
          class="search-input" 
          type="text" 
          v-model="keyword" 
          placeholder="搜索歌曲、歌手、专辑"
          confirm-type="search"
          @confirm="debouncedDoSearch"
          @input="handleInput"
        />
        <view v-if="keyword" class="clear-btn" @click="clearKeyword">
          <text class="icon">✕</text>
        </view>
      </view>
      <text v-if="keyword" class="cancel-btn" @click="cancelSearch">取消</text>
    </view>

    <view class="search-content">
      <view class="hot-search" v-if="!keyword && !results.length">
        <view class="section-title">热门搜索</view>
        <view class="hot-list">
          <view 
            v-for="(item, index) in hotSearches" 
            :key="index" 
            class="hot-item"
            @click="searchHot(item)"
          >
            <text class="rank" :class="{ 'top3': index < 3 }">{{ index + 1 }}</text>
            <text class="hot-text">{{ item }}</text>
          </view>
        </view>
      </view>

      <view class="suggestions" v-if="suggestions.length > 0 && keyword && !hasSearched">
        <view class="section-title">搜索建议</view>
        <view class="suggestion-list">
          <view 
            v-for="(suggestion, index) in suggestions" 
            :key="index" 
            class="suggestion-item"
            @click="selectSuggestion(suggestion)"
          >
            <text class="icon">🔍</text>
            <text class="suggestion-text">{{ suggestion }}</text>
          </view>
        </view>
      </view>

      <view class="search-results" v-if="results.length > 0">
        <view class="results-header">
          <text class="results-count">找到 {{ total }} 首歌曲</text>
        </view>
        <view class="song-list">
          <view 
            v-for="(song, index) in results" 
            :key="song.musicId" 
            class="song-item"
            @click="playSong(song)"
          >
            <view class="song-index">{{ index + 1 }}</view>
            <image 
              v-if="song.cover || song.coverUrl" 
              class="song-cover" 
              :src="song.cover || song.coverUrl" 
              mode="aspectFill" 
            />
            <view class="song-info">
              <text class="song-name">{{ song.name }}</text>
              <text class="song-artist">{{ song.artist }}</text>
            </view>
            <view class="song-action" @click.stop="toggleLike(song)">
              <text class="icon">{{ isLiked(song) ? '❤️' : '🤍' }}</text>
            </view>
          </view>
        </view>
        <view class="load-more" v-if="hasMore" @click="loadMore">
          <text>{{ loadingMore ? '加载中...' : '加载更多' }}</text>
        </view>
      </view>

      <view class="empty" v-if="hasSearched && results.length === 0 && !loading">
        <text class="icon">🔍</text>
        <text class="text">未找到相关结果</text>
        <text class="hint">试试其他关键词吧</text>
      </view>
      <view class="loading" v-if="loading">
        <view class="spinner" />
        <text>搜索中...</text>
      </view>
      <view class="recent-searches" v-if="recentSearches.length > 0 && !keyword && !results.length">
        <view class="section-header">
          <text class="section-title">历史搜索</text>
          <text class="clear-link" @click="clearRecent">清空</text>
        </view>
        <view class="tag-list">
          <view 
            v-for="(item, index) in recentSearches" 
            :key="index" 
            class="tag"
            @click="searchRecent(item)"
          >
            <text>{{ item }}</text>
          </view>
        </view>
      </view>
    </view>

    <PlayerBarComp />
  </view>
</template>

<script setup lang="ts">
import { ref, computed, onMounted, onUnmounted } from "vue";
import { search, suggest } from "../../api/search";
import { playerStore } from "../../stores/player";
import PlayerBarComp from "../../components/PlayerBar/index.vue";
import { likesStore } from "../../stores/likes";
import { historyStore } from "../../stores/history";
import type { Song } from "../../types";

const keyword = ref("");
const results = ref<Song[]>([]);
const suggestions = ref<string[]>([]);
const hotSearches = ref<string[]>([
  "周杰伦", "薛之谦", "林俊杰", "邓紫棋", "张学友", "刘德华", "五月天", "王菲"
]);
const recentSearches = ref<string[]>([]);
const total = ref(0);
const page = ref(1);
const pageSize = 20;
const hasSearched = ref(false);
const loading = ref(false);
const loadingMore = ref(false);

const hasMore = computed(() => results.value.length < total.value);

let searchDebounceTimer: ReturnType<typeof setTimeout> | null = null;
let suggestDebounceTimer: ReturnType<typeof setTimeout> | null = null;
const DEBOUNCE_MS = 300;

function isLiked(song: Song): boolean {
  return likesStore.isLiked(String(song.musicId));
}

function toggleLike(song: Song) {
  likesStore.toggleLike(song);
}

function playSong(song: Song) {
  playerStore.playList([song], 0);
  historyStore.addHistory(song);
  addToRecent(song.name);
}

async function doSearch() {
  if (!keyword.value.trim()) return;
  
  loading.value = true;
  hasSearched.value = true;
  page.value = 1;
  
  try {
    const result = await search(keyword.value, page.value, pageSize);
    results.value = result.songs;
    total.value = result.total || 0;
    addToRecent(keyword.value);
  } catch (error) {
    console.error("Search error:", error);
    uni.showToast({ title: "搜索失败", icon: "none" });
  } finally {
    loading.value = false;
  }
}

async function loadMore() {
  if (loadingMore.value || !hasMore.value) return;
  
  loadingMore.value = true;
  page.value++;
  
  try {
    const result = await search(keyword.value, page.value, pageSize);
    results.value.push(...result.songs);
    total.value = result.total || total.value;
  } catch (error) {
    console.error("Load more error:", error);
    page.value--;
  } finally {
    loadingMore.value = false;
  }
}

function handleInput() {
  if (!keyword.value.trim()) {
    suggestions.value = [];
    hasSearched.value = false;
    results.value = [];
    return;
  }

  hasSearched.value = false;

  if (suggestDebounceTimer) {
    clearTimeout(suggestDebounceTimer);
  }

  if (keyword.value.length >= 2) {
    suggestDebounceTimer = setTimeout(async () => {
      try {
        const result = await suggest(keyword.value);
        suggestions.value = result.suggestions;
      } catch (error) {
        console.error("Suggest error:", error);
      }
      suggestDebounceTimer = null;
    }, DEBOUNCE_MS);
  }
}

function debouncedDoSearch() {
  if (searchDebounceTimer) {
    clearTimeout(searchDebounceTimer);
  }
  searchDebounceTimer = setTimeout(() => {
    doSearch();
    searchDebounceTimer = null;
  }, DEBOUNCE_MS);
}

function selectSuggestion(suggestion: string) {
  keyword.value = suggestion;
  suggestions.value = [];
  doSearch();
}

function searchHot(keyword: string) {
  keyword.value = keyword;
  suggestions.value = [];
  doSearch();
}

function searchRecent(keyword: string) {
  keyword.value = keyword;
  suggestions.value = [];
  doSearch();
}

function clearKeyword() {
  keyword.value = "";
  suggestions.value = [];
  results.value = [];
  hasSearched.value = false;
}

function cancelSearch() {
  clearKeyword();
}

function addToRecent(term: string) {
  const index = recentSearches.value.indexOf(term);
  if (index !== -1) {
    recentSearches.value.splice(index, 1);
  }
  recentSearches.value.unshift(term);
  if (recentSearches.value.length > 10) {
    recentSearches.value.pop();
  }
  uni.setStorageSync("recentSearches", JSON.stringify(recentSearches.value));
}

function clearRecent() {
  recentSearches.value = [];
  uni.removeStorageSync("recentSearches");
}

onMounted(() => {
  const saved = uni.getStorageSync("recentSearches");
  if (saved) {
    try {
      recentSearches.value = JSON.parse(saved);
    } catch (e) {
      console.error("Parse recent searches error:", e);
    }
  }
});

onUnmounted(() => {
  if (searchDebounceTimer) {
    clearTimeout(searchDebounceTimer);
    searchDebounceTimer = null;
  }
  if (suggestDebounceTimer) {
    clearTimeout(suggestDebounceTimer);
    suggestDebounceTimer = null;
  }
});
</script>

<style lang="scss" scoped>
.page {
  min-height: 100vh;
  background: #000;
  padding-bottom: 200rpx;
}

.search-header {
  display: flex;
  align-items: center;
  gap: 24rpx;
  padding: 100rpx 32rpx 32rpx;
}

.search-box {
  flex: 1;
  display: flex;
  align-items: center;
  gap: 16rpx;
  padding: 20rpx 28rpx;
  background: rgba(30, 41, 59, 0.6);
  border-radius: 48rpx;
}

.search-icon {
  font-size: 32rpx;
}

.search-input {
  flex: 1;
  font-size: 30rpx;
  color: #f5f5f7;
}

.clear-btn {
  width: 48rpx;
  height: 48rpx;
  display: flex;
  align-items: center;
  justify-content: center;
  background: rgba(255, 255, 255, 0.2);
  border-radius: 50%;

  .icon {
    font-size: 24rpx;
    color: #8e8e93;
  }
}

.cancel-btn {
  font-size: 30rpx;
  color: #818cf8;
}

.search-content {
  padding: 0 32rpx;
}

.section-title {
  font-size: 32rpx;
  font-weight: 700;
  color: #f5f5f7;
  margin-bottom: 24rpx;
}

.section-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 24rpx;
}

.hot-search,
.recent-searches {
  margin-bottom: 48rpx;
}

.hot-list {
  display: flex;
  flex-direction: column;
  gap: 24rpx;
}

.hot-item {
  display: flex;
  align-items: center;
  gap: 24rpx;
  padding: 16rpx 0;
}

.rank {
  width: 48rpx;
  text-align: center;
  font-size: 32rpx;
  font-weight: 700;
  color: #8e8e93;

  &.top3 {
    color: #f472b6;
  }
}

.hot-text {
  flex: 1;
  font-size: 30rpx;
  color: #f5f5f7;
}

.suggestions {
  margin-bottom: 48rpx;
}

.suggestion-list {
  display: flex;
  flex-direction: column;
}

.suggestion-item {
  display: flex;
  align-items: center;
  gap: 20rpx;
  padding: 28rpx 0;
  border-bottom: 1rpx solid rgba(255, 255, 255, 0.05);

  &:last-child {
    border-bottom: none;
  }

  .icon {
    font-size: 28rpx;
    color: #8e8e93;
  }
}

.suggestion-text {
  flex: 1;
  font-size: 30rpx;
  color: #f5f5f7;
}

.search-results {
  margin-top: 32rpx;
}

.results-header {
  margin-bottom: 24rpx;
}

.results-count {
  font-size: 28rpx;
  color: #8e8e93;
}

.song-list {
  display: flex;
  flex-direction: column;
  gap: 16rpx;
}

.song-item {
  display: flex;
  align-items: center;
  gap: 20rpx;
  padding: 20rpx;
  background: rgba(30, 41, 59, 0.4);
  border-radius: 16rpx;
}

.song-index {
  width: 48rpx;
  text-align: center;
  font-size: 28rpx;
  color: #8e8e93;
  font-weight: 500;
}

.song-cover {
  width: 80rpx;
  height: 80rpx;
  border-radius: 12rpx;
  flex-shrink: 0;
}

.song-info {
  flex: 1;
  overflow: hidden;
}

.song-name {
  display: block;
  font-size: 28rpx;
  font-weight: 500;
  color: #f5f5f7;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.song-artist {
  display: block;
  font-size: 24rpx;
  color: #8e8e93;
  margin-top: 4rpx;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.song-action {
  width: 64rpx;
  height: 64rpx;
  display: flex;
  align-items: center;
  justify-content: center;

  .icon {
    font-size: 32rpx;
  }
}

.load-more {
  text-align: center;
  padding: 32rpx;
  font-size: 28rpx;
  color: #818cf8;
}

.empty {
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  padding: 120rpx 0;
  gap: 16rpx;

  .icon {
    font-size: 80rpx;
    opacity: 0.5;
  }

  .text {
    font-size: 32rpx;
    color: #f5f5f7;
  }

  .hint {
    font-size: 28rpx;
    color: #8e8e93;
  }
}

.loading {
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  padding: 80rpx 0;
  gap: 24rpx;

  text {
    font-size: 28rpx;
    color: #8e8e93;
  }
}

.spinner {
  width: 48rpx;
  height: 48rpx;
  border: 4rpx solid rgba(255, 255, 255, 0.1);
  border-top-color: #818cf8;
  border-radius: 50%;
  animation: spin 0.8s linear infinite;
}

@keyframes spin {
  to {
    transform: rotate(360deg);
  }
}

.clear-link {
  font-size: 28rpx;
  color: #8e8e93;
}

.tag-list {
  display: flex;
  flex-wrap: wrap;
  gap: 16rpx;
}

.tag {
  padding: 16rpx 32rpx;
  background: rgba(30, 41, 59, 0.6);
  border-radius: 32rpx;

  text {
    font-size: 28rpx;
    color: #f5f5f7;
  }
}
</style>
