<template>
  <view class="song-row" :class="{ 'is-current': isCurrent }" @click="handleClick">
    <view class="index" v-if="showIndex">
      <text class="index-num">{{ index + 1 }}</text>
    </view>
    <image 
      v-if="song.cover || song.coverUrl" 
      class="cover" 
      :src="song.cover || song.coverUrl" 
      mode="aspectFill" 
    />
    <view class="info">
      <text class="title">{{ song.name }}</text>
      <text class="artist">{{ song.artist }}</text>
    </view>
    <view class="actions">
      <view class="action-btn" @click.stop="handleLike" v-if="showLike">
        <text class="icon">{{ isLiked ? '❤️' : '🤍' }}</text>
      </view>
      <view class="action-btn" @click.stop="handleMore" v-if="showMore">
        <text class="icon">•••</text>
      </view>
    </view>
  </view>
</template>

<script setup lang="ts">
import { computed } from "vue";
import { playerStore } from "../../stores/player";
import { likesStore } from "../../stores/likes";
import type { Song } from "../../types";

const props = defineProps<{
  song: Song;
  index: number;
  showIndex?: boolean;
  showLike?: boolean;
  showMore?: boolean;
}>();

const emit = defineEmits<{
  (e: "play", song: Song): void;
  (e: "like", song: Song): void;
  (e: "more", song: Song): void;
}>();

const isCurrent = computed(() => playerStore.isCurrentSong(props.song));
const isLiked = computed(() => likesStore.isLiked(String(props.song.musicId)));

function handleClick() {
  emit("play", props.song);
}

function handleLike() {
  emit("like", props.song);
}

function handleMore() {
  emit("more", props.song);
}
</script>

<style lang="scss" scoped>
.song-row {
  display: flex;
  align-items: center;
  padding: 24rpx 32rpx;
  background: rgba(30, 41, 59, 0.5);
  border-radius: 16rpx;
  transition: all 0.2s ease;
  cursor: pointer;

  &:active {
    background: rgba(30, 41, 59, 0.8);
    transform: scale(0.99);
  }

  &.is-current {
    background: rgba(129, 140, 248, 0.15);
    border: 1rpx solid rgba(129, 140, 248, 0.3);
  }
}

.index {
  width: 48rpx;
  text-align: center;
  margin-right: 16rpx;

  .index-num {
    font-size: 28rpx;
    color: #8e8e93;
    font-weight: 500;
  }
}

.cover {
  width: 96rpx;
  height: 96rpx;
  border-radius: 12rpx;
  flex-shrink: 0;
}

.info {
  flex: 1;
  margin-left: 24rpx;
  overflow: hidden;
}

.title {
  display: block;
  font-size: 30rpx;
  font-weight: 500;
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
  margin-top: 8rpx;
}

.actions {
  display: flex;
  gap: 16rpx;
  flex-shrink: 0;
}

.action-btn {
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
  }

  .icon {
    font-size: 28rpx;
  }
}
</style>
