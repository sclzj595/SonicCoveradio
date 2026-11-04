<template>
  <view class="player-bar" :class="{ 'is-expanded': isExpanded }">
    <view class="player-bar-main" @click="expandPlayer">
      <view class="cover-wrapper" :class="{ 'is-playing': playerState.isPlaying }">
        <image 
          v-if="currentSong?.cover || currentSong?.coverUrl" 
          class="cover" 
          :src="currentSong?.cover || currentSong?.coverUrl" 
          mode="aspectFill" 
        />
        <view v-else class="cover placeholder">
          <text class="icon">🎵</text>
        </view>
      </view>
      <view class="info">
        <text class="title">{{ currentSong?.name || '未播放' }}</text>
        <text class="artist">{{ currentSong?.artist || '选择一首歌开始' }}</text>
      </view>
      <view class="controls">
        <view class="btn" @click.stop="togglePlay">
          <text class="icon">{{ playerState.isPlaying ? '⏸' : '▶' }}</text>
        </view>
        <view class="btn" @click.stop="playerStore.next()">
          <text class="icon">⏭</text>
        </view>
      </view>
    </view>
    <view class="progress" v-if="playerState.duration > 0">
      <view class="progress-bar">
        <view class="progress-fill" :style="{ width: progressPercent + '%' }" />
        <view 
          class="progress-thumb" 
          :style="{ left: progressPercent + '%' }"
          @click.stop="seekTo"
        />
      </view>
      <text class="time">{{ formatTime(playerState.currentTime) }}</text>
      <text class="time">{{ formatTime(playerState.duration) }}</text>
    </view>
  </view>
</template>

<script setup lang="ts">
import { ref, computed } from "vue";
import { playerStore } from "../../stores/player";
import { likesStore } from "../../stores/likes";
import type { Song } from "../../types";

const isExpanded = ref(false);

const currentSong = computed(() => playerStore.state.current);
const playerState = computed(() => playerStore.state);

const progressPercent = computed(() => {
  if (playerState.value.duration === 0) return 0;
  return (playerState.value.currentTime / playerState.value.duration) * 100;
});

function formatTime(seconds: number): string {
  const mins = Math.floor(seconds / 60);
  const secs = Math.floor(seconds % 60);
  return `${mins}:${secs.toString().padStart(2, "0")}`;
}

function togglePlay() {
  playerStore.togglePlay();
}

function seekTo(e: Event) {
  const target = e.currentTarget as HTMLElement;
  const rect = target.getBoundingClientRect();
  const x = e.detail?.x || 0;
  const percent = (x - rect.left) / rect.width;
  playerStore.seek(percent * playerState.value.duration);
}

function expandPlayer() {
  uni.navigateTo({
    url: "/pages/immersive/index",
  });
}
</script>

<style lang="scss" scoped>
.player-bar {
  position: fixed;
  left: 24rpx;
  right: 24rpx;
  bottom: 120rpx;
  background: rgba(30, 41, 59, 0.95);
  backdrop-filter: blur(20px) saturate(180%);
  -webkit-backdrop-filter: blur(20px) saturate(180%);
  border-radius: 24rpx;
  box-shadow: 0 8rpx 32rpx rgba(0, 0, 0, 0.4);
  z-index: 1000;
  overflow: hidden;
  transition: all 0.3s ease;
}

.player-bar-main {
  display: flex;
  align-items: center;
  padding: 20rpx 24rpx;
  gap: 20rpx;
}

.cover-wrapper {
  width: 96rpx;
  height: 96rpx;
  border-radius: 12rpx;
  overflow: hidden;
  flex-shrink: 0;
}

.cover-wrapper.is-playing .cover {
  animation: rotate 20s linear infinite;
}

@keyframes rotate {
  from { transform: rotate(0deg); }
  to { transform: rotate(360deg); }
}

.cover {
  width: 100%;
  height: 100%;
  display: block;
}

.placeholder {
  display: flex;
  align-items: center;
  justify-content: center;
  background: #374151;

  .icon {
    font-size: 48rpx;
  }
}

.info {
  flex: 1;
  overflow: hidden;
}

.title {
  display: block;
  font-size: 28rpx;
  font-weight: 600;
  color: #f5f5f7;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.artist {
  display: block;
  font-size: 24rpx;
  color: #8e8e93;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
  margin-top: 4rpx;
}

.controls {
  display: flex;
  gap: 16rpx;
}

.btn {
  width: 64rpx;
  height: 64rpx;
  display: flex;
  align-items: center;
  justify-content: center;
  background: rgba(255, 255, 255, 0.1);
  border-radius: 50%;
  transition: all 0.2s ease;

  &:active {
    background: rgba(255, 255, 255, 0.2);
    transform: scale(0.95);
  }

  .icon {
    font-size: 28rpx;
    color: #f5f5f7;
  }
}

.progress {
  padding: 0 24rpx 16rpx;
  display: flex;
  align-items: center;
  gap: 16rpx;
}

.progress-bar {
  flex: 1;
  height: 6rpx;
  background: rgba(255, 255, 255, 0.1);
  border-radius: 3rpx;
  position: relative;
  cursor: pointer;
}

.progress-fill {
  height: 100%;
  background: linear-gradient(to right, #818cf8, #a78bfa);
  border-radius: 3rpx;
  transition: width 0.1s linear;
}

.progress-thumb {
  width: 24rpx;
  height: 24rpx;
  background: #fff;
  border-radius: 50%;
  position: absolute;
  top: 50%;
  transform: translate(-50%, -50%);
  box-shadow: 0 2rpx 8rpx rgba(0, 0, 0, 0.2);
  transition: left 0.1s linear;
}

.time {
  font-size: 20rpx;
  color: #8e8e93;
  min-width: 60rpx;
  text-align: center;
}
</style>
