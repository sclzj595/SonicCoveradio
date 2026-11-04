<template>
  <view class="page">
    <view class="header" v-if="playlist">
      <image 
        v-if="playlist.coverUrl" 
        class="cover" 
        :src="playlist.coverUrl" 
        mode="aspectFill" 
      />
      <view v-else class="cover placeholder">
        <text class="icon">🎵</text>
      </view>
      <view class="info">
        <text class="name">{{ playlist.name }}</text>
        <text class="desc">{{ playlist.description || '暂无简介' }}</text>
        <view class="meta">
          <text>{{ songs.length }} 首歌曲</text>
        </view>
      </view>
      <view class="actions">
        <view class="action-btn" @click="showMore">
          <text class="icon">•••</text>
        </view>
      </view>
    </view>

    <view class="content" v-if="!isLoading && songs.length > 0">
      <view class="tool-bar">
        <view class="play-all-btn" @click="playAll">
          <text class="icon">▶</text>
          <text class="text">播放全部</text>
        </view>
      </view>

      <view class="song-list">
        <view 
          v-for="(song, index) in songs" 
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
            <view class="action-btn" @click.stop="toggleLike(song)">
              <text class="icon">{{ isLiked(song) ? '❤️' : '🤍' }}</text>
            </view>
            <view class="action-btn" @click.stop="showSongMenu(song)">
              <text class="icon">•••</text>
            </view>
          </view>
        </view>
      </view>
    </view>

    <view class="loading" v-if="isLoading">
      <view class="spinner" />
      <text>加载中...</text>
    </view>

    <view class="empty" v-else-if="songs.length === 0">
      <text class="icon">🎵</text>
      <text class="text">歌单为空</text>
      <view class="btn" @click="importSongs">
        <text>添加歌曲</text>
      </view>
    </view>

    <PlayerBarComp />
  </view>
</template>

<script setup lang="ts">
import { ref, onMounted } from "vue";
import { onLoad } from "@dcloudio/uni-app";
import { getPlaylistDetail, addSongToPlaylist, removeSongFromPlaylist, deletePlaylist } from "../../api/playlist";
import { playerStore } from "../../stores/player";
import PlayerBarComp from "../../components/PlayerBar/index.vue";
import { likesStore } from "../../stores/likes";
import type { Song, Playlist } from "../../types";

const playlist = ref<Playlist | null>(null);
const songs = ref<Song[]>([]);
const isLoading = ref(false);
const playlistId = ref("");

function isLiked(song: Song): boolean {
  return likesStore.isLiked(String(song.musicId));
}

function toggleLike(song: Song) {
  likesStore.toggleLike(song);
}

function playSong(index: number) {
  playerStore.playList(songs.value, index);
}

function playAll() {
  if (songs.value.length > 0) {
    playerStore.playList(songs.value, 0);
  }
}

function showMore() {
  uni.showActionSheet({
    itemList: ["编辑歌单信息", "删除歌单"],
    success: (res) => {
      switch (res.tapIndex) {
        case 0:
          uni.showToast({ title: "功能开发中", icon: "none" });
          break;
        case 1:
          confirmDelete();
          break;
      }
    },
  });
}

function showSongMenu(song: Song) {
  uni.showActionSheet({
    itemList: ["从歌单移除", "分享", "添加到其他歌单"],
    success: async (res) => {
      switch (res.tapIndex) {
        case 0:
          if (playlistId.value) {
            try {
              await removeSongFromPlaylist(playlistId.value, String(song.musicId));
              songs.value = songs.value.filter(s => s.musicId !== song.musicId);
              uni.showToast({ title: "移除成功", icon: "success" });
            } catch (error) {
              console.error("Remove song error:", error);
              uni.showToast({ title: "移除失败", icon: "none" });
            }
          }
          break;
        case 1:
          uni.showToast({ title: "分享功能开发中", icon: "none" });
          break;
        case 2:
          uni.showToast({ title: "功能开发中", icon: "none" });
          break;
      }
    },
  });
}

function confirmDelete() {
  uni.showModal({
    title: "确认删除",
    content: "确定要删除这个歌单吗？",
    success: async (res) => {
      if (res.confirm && playlistId.value) {
        try {
          await deletePlaylist(playlistId.value);
          uni.navigateBack();
          uni.showToast({ title: "删除成功", icon: "success" });
        } catch (error) {
          console.error("Delete playlist error:", error);
          uni.showToast({ title: "删除失败", icon: "none" });
        }
      }
    },
  });
}

function importSongs() {
  uni.navigateTo({
    url: "/pages/search/index",
  });
}

async function loadPlaylist() {
  if (!playlistId.value) return;

  isLoading.value = true;
  try {
    const result = await getPlaylistDetail(playlistId.value);
    playlist.value = result.playlist;
    songs.value = result.songs;
  } catch (error) {
    console.error("Load playlist error:", error);
    uni.showToast({ title: "加载失败", icon: "none" });
  } finally {
    isLoading.value = false;
  }
}

onLoad((options: { id?: string }) => {
  if (options?.id) {
    playlistId.value = options.id;
    loadPlaylist();
  }
});

onMounted(() => {
  if (!playlistId.value) {
    uni.showToast({ title: "参数错误", icon: "none" });
    uni.navigateBack();
  }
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
  gap: 24rpx;
  padding: 100rpx 32rpx 32rpx;
}

.cover {
  width: 240rpx;
  height: 240rpx;
  border-radius: 20rpx;
  flex-shrink: 0;
  box-shadow: 0 8rpx 32rpx rgba(0, 0, 0, 0.4);
}

.cover.placeholder {
  display: flex;
  align-items: center;
  justify-content: center;
  background: linear-gradient(135deg, #374151, #1f2937);

  .icon {
    font-size: 96rpx;
  }
}

.info {
  flex: 1;
  overflow: hidden;
}

.name {
  display: block;
  font-size: 36rpx;
  font-weight: 700;
  color: #f5f5f7;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.desc {
  display: block;
  font-size: 26rpx;
  color: #8e8e93;
  margin-top: 8rpx;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.meta {
  margin-top: 16rpx;

  text {
    font-size: 24rpx;
    color: #8e8e93;
  }
}

.actions {
  flex-shrink: 0;
}

.action-btn {
  width: 64rpx;
  height: 64rpx;
  display: flex;
  align-items: center;
  justify-content: center;

  .icon {
    font-size: 32rpx;
    color: #8e8e93;
  }
}

.content {
  padding: 0 32rpx;
}

.tool-bar {
  margin-bottom: 24rpx;
}

.play-all-btn {
  display: inline-flex;
  align-items: center;
  gap: 12rpx;
  padding: 16rpx 32rpx;
  background: linear-gradient(135deg, #818cf8, #a78bfa);
  border-radius: 32rpx;

  .icon {
    font-size: 28rpx;
    color: #fff;
  }

  .text {
    font-size: 28rpx;
    font-weight: 600;
    color: #fff;
  }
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
  display: flex;
  gap: 16rpx;
  flex-shrink: 0;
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
