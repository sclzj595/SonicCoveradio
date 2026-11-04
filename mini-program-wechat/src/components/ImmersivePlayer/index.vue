<template>
  <view class="immersive-player" @tap="handleTap">
    <image 
      v-if="currentSong?.cover || currentSong?.coverUrl" 
      class="background" 
      :src="currentSong?.cover || currentSong?.coverUrl" 
      mode="aspectFill" 
    />
    <view class="overlay" />
    
    <view class="content" :class="{ 'controls-hidden': !controlsVisible }">
      <view class="top-bar">
        <view class="back-btn" @click.stop="goBack">
          <text class="icon">✕</text>
        </view>
        <view class="song-info">
          <text class="song-name">{{ currentSong?.name || '' }}</text>
          <text class="artist-name">{{ currentSong?.artist || '' }}</text>
        </view>
        <view class="like-btn" @click.stop="handleLike">
          <text class="icon">{{ isLiked ? '❤️' : '🤍' }}</text>
        </view>
      </view>

      <view class="vinyl-container" :class="{ rotating: isPlaying }">
        <image 
          v-if="currentSong?.cover || currentSong?.coverUrl" 
          class="vinyl" 
          :src="currentSong?.cover || currentSong?.coverUrl" 
          mode="aspectFill" 
        />
        <view v-else class="vinyl placeholder">
          <text class="icon">🎵</text>
        </view>
        <view class="vinyl-ring" />
      </view>

      <scroll-view 
        class="lyric-scroll" 
        scroll-y 
        :scroll-into-view="'lyric-' + currentLyricIndex"
        scroll-with-animation
      >
        <view 
          v-for="(item, index) in lyrics" 
          :key="index" 
          :id="'lyric-' + index"
          class="lyric-item"
          :class="{ current: index === currentLyricIndex }"
        >
          <text>{{ item.text }}</text>
        </view>
        <view v-if="lyrics.length === 0 && currentSong" class="no-lyric">
          <text>暂无歌词</text>
        </view>
      </scroll-view>

      <view class="bottom-controls">
        <view class="progress-section">
          <text class="time">{{ formatTime(currentTime) }}</text>
          <view class="progress-bar" @click.stop="seekTo">
            <view class="progress-fill" :style="{ width: progressPercent + '%' }" />
            <view class="progress-thumb" :style="{ left: progressPercent + '%' }" />
          </view>
          <text class="time">{{ formatTime(duration) }}</text>
        </view>

        <view class="main-controls">
          <view class="ctrl-btn" @click.stop="togglePlayMode">
            <text class="icon">{{ playModeIcon }}</text>
          </view>
          <view class="ctrl-btn" @click.stop="playerStore.prev()">
            <text class="icon">⏮</text>
          </view>
          <view class="play-btn" @click.stop="togglePlay">
            <text class="icon">{{ isPlaying ? '⏸' : '▶' }}</text>
          </view>
          <view class="ctrl-btn" @click.stop="playerStore.next()">
            <text class="icon">⏭</text>
          </view>
          <view class="ctrl-btn" @click.stop="toggleSpeed">
            <text class="speed-text">{{ playbackSpeed }}x</text>
          </view>
        </view>
      </view>
    </view>

    <view class="menu-overlay" v-if="showMenu" @click="closeMenu">
      <view class="menu-panel glass" @click.stop>
        <view class="menu-title">{{ playModeIcon }} 播放设置</view>
        <view class="menu-item" v-for="speed in speeds" :key="speed" @click="setSpeed(speed)">
          <text class="menu-text">{{ speed }}x</text>
          <text v-if="speed === playbackSpeed" class="check">✓</text>
        </view>
      </view>
    </view>
  </view>
</template>

<script setup lang="ts">
import { ref, computed, onMounted, onUnmounted } from "vue";
import { playerStore } from "../../stores/player";
import { likesStore } from "../../stores/likes";
import type { PlaybackSpeed } from "../../types";

const controlsVisible = ref(true);
const showMenu = ref(false);

let hideTimer: ReturnType<typeof setTimeout> | null = null;

const currentSong = computed(() => playerStore.state.current);
const isPlaying = computed(() => playerStore.state.isPlaying);
const currentTime = computed(() => playerStore.state.currentTime);
const duration = computed(() => playerStore.state.duration);
const lyrics = computed(() => playerStore.state.lyrics);
const currentLyricIndex = computed(() => playerStore.state.currentLyricIndex);
const playbackSpeed = computed(() => playerStore.state.playbackSpeed);
const playModeIcon = computed(() => playerStore.getPlayModeIcon());

const isLiked = computed(() => {
  if (!currentSong.value) return false;
  return likesStore.isLiked(String(currentSong.value.musicId));
});

const progressPercent = computed(() => {
  if (duration.value === 0) return 0;
  return (currentTime.value / duration.value) * 100;
});

const speeds: PlaybackSpeed[] = [0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0];

function formatTime(seconds: number): string {
  const mins = Math.floor(seconds / 60);
  const secs = Math.floor(seconds % 60);
  return `${mins}:${secs.toString().padStart(2, "0")}`;
}

function handleTap() {
  controlsVisible.value = !controlsVisible.value;
  if (controlsVisible.value) {
    resetHideTimer();
  }
}

function resetHideTimer() {
  if (hideTimer) {
    clearTimeout(hideTimer);
  }
  hideTimer = setTimeout(() => {
    controlsVisible.value = false;
  }, 3000);
}

function togglePlay() {
  playerStore.togglePlay();
}

function togglePlayMode() {
  playerStore.togglePlayMode();
}

function toggleSpeed() {
  const currentIndex = speeds.indexOf(playbackSpeed.value);
  const nextIndex = (currentIndex + 1) % speeds.length;
  playerStore.setPlaybackSpeed(speeds[nextIndex]);
}

function seekTo(e: Event) {
  const target = e.currentTarget as HTMLElement;
  const rect = target.getBoundingClientRect();
  const x = e.detail?.x || 0;
  const percent = (x - rect.left) / rect.width;
  playerStore.seek(percent * duration.value);
}

function handleLike() {
  if (currentSong.value) {
    likesStore.toggleLike(currentSong.value);
  }
}

function goBack() {
  uni.navigateBack();
}

function closeMenu() {
  showMenu.value = false;
}

function setSpeed(speed: PlaybackSpeed) {
  playerStore.setPlaybackSpeed(speed);
  closeMenu();
}

onMounted(() => {
  resetHideTimer();
});

onUnmounted(() => {
  if (hideTimer) {
    clearTimeout(hideTimer);
  }
});
</script>

<style lang="scss" scoped>
.immersive-player {
  position: fixed;
  top: 0;
  left: 0;
  right: 0;
  bottom: 0;
  z-index: 10000;
  overflow: hidden;
  background: #000;
}

.background {
  position: absolute;
  top: 0;
  left: 0;
  width: 100%;
  height: 100%;
  filter: blur(80px) brightness(0.5);
  transform: scale(1.2);
}

.overlay {
  position: absolute;
  top: 0;
  left: 0;
  width: 100%;
  height: 100%;
  background: linear-gradient(to bottom, rgba(0, 0, 0, 0.3) 0%, rgba(0, 0, 0, 0.8) 100%);
}

.content {
  position: relative;
  z-index: 1;
  display: flex;
  flex-direction: column;
  height: 100%;
  padding: 100rpx 48rpx 60rpx;
  transition: opacity 0.3s ease;

  &.controls-hidden {
    .top-bar,
    .bottom-controls {
      opacity: 0;
      pointer-events: none;
    }
  }
}

.top-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  transition: opacity 0.3s ease;
}

.back-btn,
.like-btn {
  width: 72rpx;
  height: 72rpx;
  display: flex;
  align-items: center;
  justify-content: center;
  background: rgba(255, 255, 255, 0.1);
  border-radius: 50%;
  backdrop-filter: blur(10px);

  .icon {
    font-size: 32rpx;
    color: #fff;
  }
}

.song-info {
  flex: 1;
  text-align: center;
  margin: 0 32rpx;
}

.song-name {
  display: block;
  font-size: 36rpx;
  font-weight: 700;
  color: #fff;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.artist-name {
  display: block;
  font-size: 26rpx;
  color: rgba(255, 255, 255, 0.7);
  margin-top: 8rpx;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.vinyl-container {
  position: relative;
  width: 480rpx;
  height: 480rpx;
  margin: 48rpx auto;
  transition: transform 0.3s ease;
}

.vinyl {
  width: 100%;
  height: 100%;
  border-radius: 50%;
  box-shadow: 0 20rpx 60rpx rgba(0, 0, 0, 0.5);
}

.vinyl.placeholder {
  display: flex;
  align-items: center;
  justify-content: center;
  background: linear-gradient(135deg, #374151, #1f2937);

  .icon {
    font-size: 120rpx;
  }
}

.vinyl-ring {
  position: absolute;
  top: -20rpx;
  left: -20rpx;
  right: -20rpx;
  bottom: -20rpx;
  border: 8rpx solid rgba(255, 255, 255, 0.1);
  border-radius: 50%;
}

.rotating .vinyl {
  animation: spin 30s linear infinite;
}

@keyframes spin {
  from { transform: rotate(0deg); }
  to { transform: rotate(360deg); }
}

.lyric-scroll {
  flex: 1;
  margin: 0 -48rpx;
  padding: 0 48rpx;
}

.lyric-item {
  padding: 20rpx 0;
  text-align: center;
  color: rgba(255, 255, 255, 0.5);
  font-size: 28rpx;
  transition: all 0.3s ease;

  &.current {
    color: #fff;
    font-size: 32rpx;
    font-weight: 600;
  }
}

.no-lyric {
  text-align: center;
  color: rgba(255, 255, 255, 0.5);
  padding: 40rpx 0;
}

.bottom-controls {
  padding-top: 32rpx;
  transition: opacity 0.3s ease;
}

.progress-section {
  display: flex;
  align-items: center;
  gap: 20rpx;
  margin-bottom: 32rpx;
}

.time {
  font-size: 24rpx;
  color: rgba(255, 255, 255, 0.7);
  min-width: 60rpx;
}

.progress-bar {
  flex: 1;
  height: 8rpx;
  background: rgba(255, 255, 255, 0.2);
  border-radius: 4rpx;
  position: relative;
}

.progress-fill {
  height: 100%;
  background: linear-gradient(to right, #818cf8, #f472b6);
  border-radius: 4rpx;
  transition: width 0.1s linear;
}

.progress-thumb {
  width: 28rpx;
  height: 28rpx;
  background: #fff;
  border-radius: 50%;
  position: absolute;
  top: 50%;
  transform: translate(-50%, -50%);
  box-shadow: 0 2rpx 8rpx rgba(0, 0, 0, 0.3);
}

.main-controls {
  display: flex;
  align-items: center;
  justify-content: space-around;
}

.ctrl-btn {
  width: 80rpx;
  height: 80rpx;
  display: flex;
  align-items: center;
  justify-content: center;
  background: rgba(255, 255, 255, 0.1);
  border-radius: 50%;
  backdrop-filter: blur(10px);

  .icon {
    font-size: 36rpx;
    color: #fff;
  }

  .speed-text {
    font-size: 24rpx;
    color: #fff;
    font-weight: 600;
  }
}

.play-btn {
  width: 120rpx;
  height: 120rpx;
  display: flex;
  align-items: center;
  justify-content: center;
  background: linear-gradient(135deg, #818cf8, #a78bfa);
  border-radius: 50%;
  box-shadow: 0 8rpx 32rpx rgba(129, 140, 248, 0.4);

  .icon {
    font-size: 48rpx;
    color: #fff;
  }
}

.menu-overlay {
  position: fixed;
  top: 0;
  left: 0;
  right: 0;
  bottom: 0;
  background: rgba(0, 0, 0, 0.6);
  display: flex;
  align-items: flex-end;
  z-index: 10001;
}

.menu-panel {
  width: 100%;
  background: rgba(30, 41, 59, 0.95);
  border-radius: 32rpx 32rpx 0 0;
  padding: 48rpx 48rpx 68rpx;
  padding-bottom: calc(68rpx + env(safe-area-inset-bottom));
}

.glass {
  backdrop-filter: blur(40px) saturate(180%);
  -webkit-backdrop-filter: blur(40px) saturate(180%);
}

.menu-title {
  font-size: 36rpx;
  font-weight: 700;
  color: #fff;
  margin-bottom: 32rpx;
}

.menu-item {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 32rpx 0;
  border-bottom: 1rpx solid rgba(255, 255, 255, 0.1);

  &:last-child {
    border-bottom: none;
  }
}

.menu-text {
  font-size: 32rpx;
  color: #fff;
}

.check {
  font-size: 32rpx;
  color: #818cf8;
}
</style>
