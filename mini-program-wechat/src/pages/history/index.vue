<template>
  <view class="page">
    <view class="header">
      <text class="title">播放历史</text>
      <view v-if="historySongs.length > 0" class="clear-btn" @click="clearAll">
        <text>清空</text>
      </view>
    </view>

    <view class="content" v-if="historySongs.length > 0">
      <view class="song-list">
        <view 
          v-for="(song, index) in historySongs" 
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
          <view class="song-info">
            <text class="song-name">{{ song.name }}</text>
            <text class="song-artist">{{ song.artist }}</text>
          </view>
          <view class="song-actions">
            <view class="action-btn" @click.stop="removeFromHistory(song)">
              <text class="icon">✕</text>
            </view>
          </view>
        </view>
      </view>
    </view>

    <view class="empty" v-else>
      <text class="icon">📜</text>
      <text class="text">暂无播放记录</text>
      <view class="btn" @click="goHome">
        <text>去听歌</text>
      </view>
    </view>

    <PlayerBarComp />
  </view>
</template>

<script setup lang="ts">
import { computed, onMounted } from "vue";
import { onShow } from "@dcloudio/uni-app";
import { historyStore } from "../../stores/history";
import { playerStore } from "../../stores/player";
import PlayerBarComp from "../../components/PlayerBar/index.vue";
import type { Song } from "../../types";

const historySongs = computed(() => historyStore.state.songs);

function playSong(index: number) {
  playerStore.playList(historySongs.value, index);
}

async function removeFromHistory(song: Song) {
  await historyStore.removeHistory(String(song.musicId));
}

function clearAll() {
  uni.showModal({
    title: "确认清空",
    content: "确定要清空所有播放历史吗？",
    success: async (res) => {
      if (res.confirm) {
        await historyStore.clearHistory();
        uni.showToast({ title: "已清空", icon: "success" });
      }
    },
  });
}

function goHome() {
  uni.switchTab({
    url: "/pages/home/index",
  });
}

onShow(() => {
  historyStore.fetchHistory();
});

onMounted(() => {
  historyStore.fetchHistory();
});
</script>

<style lang="scss" scoped>
.page {
  min-height: 100vh;
  background: #000;
  padding-bottom: 200rpx;
}

.header {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 100rpx 32rpx 32rpx;
}

.title {
  font-size: 44rpx;
  font-weight: 700;
  color: #f5f5f7;
}

.clear-btn {
  padding: 12rpx 28rpx;
  background: rgba(255, 255, 255, 0.1);
  border-radius: 32rpx;

  text {
    font-size: 28rpx;
    color: #8e8e93;
  }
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
  flex-shrink: 0;
}

.action-btn {
  width: 64rpx;
  height: 64rpx;
  display: flex;
  align-items: center;
  justify-content: center;

  .icon {
    font-size: 28rpx;
    color: #8e8e93;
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
</style>
