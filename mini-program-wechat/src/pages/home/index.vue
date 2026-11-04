<template>
  <view class="page">
    <view class="header">
      <view class="logo">
        <text class="logo-text">SonicCoveradio</text>
      </view>
      <view class="header-actions">
        <view class="action-btn" @click="goSearch">
          <text class="icon">🔍</text>
        </view>
      </view>
    </view>

    <view class="quick-actions">
      <view class="quick-btn" @click="goImmersive" v-if="hasCurrentSong">
        <image class="quick-cover" :src="currentSong?.cover || currentSong?.coverUrl" mode="aspectFill" />
        <view class="quick-info">
          <text class="quick-title">{{ currentSong?.name }}</text>
          <text class="quick-artist">{{ currentSong?.artist }}</text>
        </view>
        <text class="quick-icon">{{ playerState.isPlaying ? '⏸' : '▶' }}</text>
      </view>
      <view class="quick-btn placeholder" @click="goSearch" v-else>
        <text class="quick-icon">🎵</text>
        <text class="quick-text">开始探索音乐</text>
      </view>
    </view>

    <view class="section" v-if="recentPlaylists.length > 0">
      <view class="section-header">
        <text class="section-title">最近歌单</text>
        <text class="section-link" @click="goPlaylists">查看全部</text>
      </view>
      <view class="playlist-grid">
        <view 
          v-for="playlist in recentPlaylists" 
          :key="playlist.id" 
          class="playlist-card"
          @click="openPlaylist(playlist)"
        >
          <image 
            v-if="playlist.coverUrl" 
            class="playlist-cover" 
            :src="playlist.coverUrl" 
            mode="aspectFill" 
          />
          <view v-else class="playlist-cover placeholder">
            <text class="icon">🎵</text>
          </view>
          <view class="playlist-info">
            <text class="playlist-name">{{ playlist.name }}</text>
            <text class="playlist-count">{{ playlist.songCount }} 首</text>
          </view>
        </view>
      </view>
    </view>

    <view class="section" v-if="recommendSongs.length > 0">
      <view class="section-header">
        <text class="section-title">为你推荐</text>
      </view>
      <view class="song-list">
        <view 
          v-for="(song, index) in recommendSongs" 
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
    </view>

    <view class="empty-state" v-if="recentPlaylists.length === 0 && recommendSongs.length === 0">
      <text class="icon">🎵</text>
      <text class="text">暂无内容</text>
      <view class="btn" @click="goSearch">
        <text>去搜索</text>
      </view>
    </view>

    <PlayerBarComp />
  </view>
</template>

<script setup lang="ts">
import { ref, computed, onMounted } from "vue";
import { onShow } from "@dcloudio/uni-app";
import { playerStore } from "../../stores/player";
import PlayerBarComp from "../../components/PlayerBar/index.vue";
import { likesStore } from "../../stores/likes";
import { historyStore } from "../../stores/history";
import { getPlaylists } from "../../api/playlist";
import type { Song, Playlist } from "../../types";

const recentPlaylists = ref<Playlist[]>([]);
const recommendSongs = ref<Song[]>([]);

const currentSong = computed(() => playerStore.state.current);
const playerState = computed(() => playerStore.state);
const hasCurrentSong = computed(() => !!currentSong.value);

function isLiked(song: Song): boolean {
  return likesStore.isLiked(String(song.musicId));
}

function toggleLike(song: Song) {
  likesStore.toggleLike(song);
}

function playSong(song: Song) {
  playerStore.playList([song], 0);
  historyStore.addHistory(song);
}

function goSearch() {
  uni.switchTab({
    url: "/pages/search/index",
  });
}

function goPlaylists() {
  uni.switchTab({
    url: "/pages/playlists/index",
  });
}

function goImmersive() {
  if (currentSong.value) {
    uni.navigateTo({
      url: "/pages/immersive/index",
    });
  }
}

function openPlaylist(playlist: Playlist) {
  uni.navigateTo({
    url: `/pages/playlist-detail/index?id=${playlist.id}`,
  });
}

async function loadData() {
  try {
    const result = await getPlaylists(1, 6);
    recentPlaylists.value = result.playlists;
  } catch (error) {
    console.error("Load playlists error:", error);
    uni.showToast({ title: "歌单加载失败", icon: "none" });
  }
}

onShow(() => {
  loadData();
});

onMounted(() => {
  try {
    playerStore.init();
  } catch (e) {
    console.error("Player init error:", e);
  }
  likesStore.fetchLikes();
  historyStore.fetchHistory();
});
</script>

<style lang="scss" scoped>
.page {
  min-height: 100vh;
  background: linear-gradient(180deg, #1a1a2e 0%, #000000 100%);
  padding-bottom: 200rpx;
}

.header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 100rpx 32rpx 32rpx;
}

.logo-text {
  font-size: 44rpx;
  font-weight: 700;
  background: linear-gradient(135deg, #818cf8, #f472b6);
  -webkit-background-clip: text;
  -webkit-text-fill-color: transparent;
  background-clip: text;
}

.header-actions {
  display: flex;
  gap: 16rpx;
}

.action-btn {
  width: 72rpx;
  height: 72rpx;
  display: flex;
  align-items: center;
  justify-content: center;
  background: rgba(255, 255, 255, 0.1);
  border-radius: 50%;

  .icon {
    font-size: 32rpx;
  }
}

.quick-actions {
  padding: 0 32rpx;
  margin-bottom: 48rpx;
}

.quick-btn {
  display: flex;
  align-items: center;
  gap: 20rpx;
  padding: 24rpx;
  background: rgba(30, 41, 59, 0.6);
  border-radius: 24rpx;
  backdrop-filter: blur(20px);
}

.quick-btn.placeholder {
  justify-content: center;

  .quick-icon {
    font-size: 48rpx;
  }

  .quick-text {
    font-size: 32rpx;
    color: #f5f5f7;
  }
}

.quick-cover {
  width: 96rpx;
  height: 96rpx;
  border-radius: 16rpx;
}

.quick-info {
  flex: 1;
  overflow: hidden;
}

.quick-title {
  display: block;
  font-size: 32rpx;
  font-weight: 600;
  color: #f5f5f7;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.quick-artist {
  display: block;
  font-size: 26rpx;
  color: #8e8e93;
  margin-top: 8rpx;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.quick-icon {
  font-size: 48rpx;
}

.section {
  padding: 0 32rpx;
  margin-bottom: 48rpx;
}

.section-header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  margin-bottom: 24rpx;
}

.section-title {
  font-size: 36rpx;
  font-weight: 700;
  color: #f5f5f7;
}

.section-link {
  font-size: 28rpx;
  color: #818cf8;
}

.playlist-grid {
  display: grid;
  grid-template-columns: repeat(2, 1fr);
  gap: 24rpx;
}

.playlist-card {
  background: rgba(30, 41, 59, 0.4);
  border-radius: 20rpx;
  overflow: hidden;
}

.playlist-cover {
  width: 100%;
  height: 240rpx;
}

.playlist-cover.placeholder {
  display: flex;
  align-items: center;
  justify-content: center;
  background: linear-gradient(135deg, #374151, #1f2937);

  .icon {
    font-size: 64rpx;
  }
}

.playlist-info {
  padding: 16rpx 20rpx 20rpx;
}

.playlist-name {
  display: block;
  font-size: 28rpx;
  font-weight: 600;
  color: #f5f5f7;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.playlist-count {
  display: block;
  font-size: 24rpx;
  color: #8e8e93;
  margin-top: 4rpx;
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

.empty-state {
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  padding: 120rpx 0;
  gap: 24rpx;

  .icon {
    font-size: 80rpx;
    opacity: 0.5;
  }

  .text {
    font-size: 32rpx;
    color: #8e8e93;
  }

  .btn {
    padding: 20rpx 48rpx;
    background: #818cf8;
    border-radius: 48rpx;

    text {
      font-size: 32rpx;
      font-weight: 600;
      color: #fff;
    }
  }
}
</style>
