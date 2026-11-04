<template>
  <view>
    <slot />
  </view>
</template>

<script setup lang="ts">
import { onLaunch, onShow, onHide } from "@dcloudio/uni-app";
import { authStore } from "./stores/auth";
import { themeStore } from "./stores/theme";
import { deviceStore } from "./stores/device";
import { playerStore } from "./stores/player";

onLaunch(() => {
  themeStore.init();
  deviceStore.init();
  authStore.init();
  playerStore.init();
});

onShow(() => {});

onHide(() => {});
</script>

<style lang="scss">
page {
  background-color: #000000;
  color: #f5f5f7;
  font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, "Helvetica Neue", Arial, sans-serif;
}

.page {
  min-height: 100vh;
  background-color: #000000;
}

.glass {
  background: rgba(30, 41, 59, 0.7);
  backdrop-filter: blur(20px) saturate(180%);
  -webkit-backdrop-filter: blur(20px) saturate(180%);
}

.section {
  padding: 32rpx;
}

.section-header {
  display: flex;
  justify-content: space-between;
  align-items: center;
  margin-bottom: 24rpx;
}

.section-title {
  font-size: 32rpx;
  font-weight: 600;
  color: #f5f5f7;
}

.result-count {
  font-size: 24rpx;
  color: #8e8e93;
}

.song-list {
  display: flex;
  flex-direction: column;
  gap: 16rpx;
}

.empty-state {
  display: flex;
  flex-direction: column;
  align-items: center;
  justify-content: center;
  padding: 100rpx 0;
  gap: 24rpx;

  image {
    width: 120rpx;
    height: 120rpx;
    opacity: 0.3;
  }

  text {
    font-size: 28rpx;
    color: #8e8e93;
  }
}

.playlist-grid {
  display: grid;
  grid-template-columns: repeat(2, 1fr);
  gap: 24rpx;
}

.playlist-card {
  background: rgba(30, 41, 59, 0.5);
  border-radius: 16rpx;
  overflow: hidden;

  .playlist-cover {
    width: 100%;
    height: 240rpx;
  }

  .playlist-name {
    display: block;
    padding: 16rpx;
    font-size: 28rpx;
    font-weight: 500;
    color: #f5f5f7;
    overflow: hidden;
    text-overflow: ellipsis;
    white-space: nowrap;
  }

  .playlist-count,
  .playlist-playcount {
    display: block;
    padding: 0 16rpx 16rpx;
    font-size: 24rpx;
    color: #8e8e93;
  }
}

.content {
  height: calc(100vh - 100rpx);
  padding-bottom: 200rpx;
}
</style>
