<template>
  <view class="page">
    <view class="header">
      <text class="title">我的收藏</text>
      <view class="count">{{ likesStore.count.value }} 首歌曲</view>
    </view>

    <view class="content" v-if="likesSongs.length > 0">
      <view class="song-list">
        <view 
          v-for="(song, index) in likesSongs" 
          :key="song.musicId" 
          class="song-item"
          @click="playSong(index)"
        >
          <view class="song-index">{{ index + 1 }}</view>
          <image 
            v-if="song.cover || song.coverUrl" 
            class="song-cover" 
            :src="song.cover || song.coverUrl" 
            mode="aspectFill" 
          />
          <view v-else class="song-cover placeholder">
            <text class="icon">🎵</text>
          </view>
          <view class="song-info">
            <text class="song-name">{{ song.name }}</text>
            <text class="song-artist">{{ song.artist }}</text>
          </view>
          <view class="song-actions">
            <view class="action-btn" @click.stop="toggleLike(song)">
              <text class="icon">❤️</text>
            </view>
          </view>
        </view>
      </view>

      <view class="play-all" @click="playAll">
        <text class="icon">▶</text>
        <text class="text">播放全部</text>
      </view>
    </view>

    <view class="empty" v-else-if="!isLoading">
      <text class="icon">❤️</text>
      <text class="text">还没有收藏的歌曲</text>
      <view class="btn" @click="goSearch">
        <text>去发现好音乐</text>
      </view>
    </view>

    <view class="loading" v-else>
      <view class="spinner" />
      <text>加载中...</text>
    </view>

    <PlayerBarComp />
  </view>
</template>

<script setup lang="ts">
import { ref, computed, onMounted } from "vue";
import { onShow } from "@dcloudio/uni-app";
import { likesStore } from "../../stores/likes";
import { playerStore } from "../../stores/player";
import PlayerBarComp from "../../components/PlayerBar/index.vue";
import type { Song } from "../../types";

const isLoading = ref(false);

const likesSongs = computed(() => likesStore.state.songs);

async function loadLikes() {
  isLoading.value = true;
  await likesStore.fetchLikes();
  isLoading.value = false;
}

function playSong(index: number) {
  playerStore.playList(likesSongs.value, index);
}

function playAll() {
  if (likesSongs.value.length > 0) {
    playerStore.playList(likesSongs.value, 0);
  }
}

function toggleLike(song: Song) {
  likesStore.toggleLike(song);
}

function goSearch() {
  uni.switchTab({
    url: "/pages/search/index",
  });
}

onShow(() => {
  loadLikes();
});

onMounted(() => {
  loadLikes();
});
</script>

<style lang="scss" scoped>
.page {
  min-height: 100vh;
  background: #000;
  padding-bottom: 200rpx;
}

.header {
  padding: 100rpx 32rpx 32rpx;
}

.title {
  display: block;
  font-size: 44rpx;
  font-weight: 700;
  color: #f5f5f7;
}

.count {
  display: block;
  font-size: 28rpx;
  color: #8e8e93;
  margin-top: 8rpx;
}

.content {
  padding: 0 32rpx;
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

.song-cover.placeholder {
  display: flex;
  align-items: center;
  justify-content: center;
  background: #374151;

  .icon {
    font-size: 32rpx;
  }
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

.song-actions {
  display: flex;
  gap: 16rpx;
}

.action-btn {
  width: 64rpx;
  height: 64rpx;
  display: flex;
  align-items: center;
  justify-content: center;

  .icon {
    font-size: 32rpx;
  }
}

.play-all {
  display: flex;
  align-items: center;
  justify-content: center;
  gap: 16rpx;
  margin-top: 48rpx;
  padding: 28rpx 48rpx;
  background: linear-gradient(135deg, #818cf8, #a78bfa);
  border-radius: 48rpx;

  .icon {
    font-size: 32rpx;
    color: #fff;
  }

  .text {
    font-size: 32rpx;
    font-weight: 600;
    color: #fff;
  }
}

.empty {
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  padding: 120rpx 64rpx;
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
    margin-top: 24rpx;

    text {
      font-size: 30rpx;
      font-weight: 600;
      color: #fff;
    }
  }
}

.loading {
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  padding: 120rpx 0;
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
</style>
