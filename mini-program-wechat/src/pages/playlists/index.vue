<template>
  <view class="page">
    <view class="header">
      <text class="title">我的歌单</text>
      <view class="create-btn" @click="showCreateDialog = true">
        <text class="icon">+</text>
        <text class="text">创建</text>
      </view>
    </view>

    <view class="playlist-list" v-if="playlists.length > 0">
      <view 
        v-for="playlist in playlists" 
        :key="playlist.id" 
        class="playlist-item"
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
          <text class="playlist-desc">{{ playlist.description || '暂无简介' }}</text>
          <view class="playlist-meta">
            <text class="meta-item">{{ playlist.songCount || 0 }} 首</text>
            <text class="meta-item">{{ formatPlayCount(playlist.playCount) }}</text>
          </view>
        </view>
        <view class="playlist-actions">
          <view class="action-btn" @click.stop="openMenu(playlist)">
            <text class="icon">•••</text>
          </view>
        </view>
      </view>
    </view>

    <view class="empty" v-else>
      <text class="icon">📋</text>
      <text class="text">还没有歌单</text>
      <view class="btn" @click="showCreateDialog = true">
        <text>创建第一个歌单</text>
      </view>
      <view class="btn-secondary" @click="importPlaylists">
        <text>导入网易云歌单</text>
      </view>
    </view>

    <view class="create-dialog" v-if="showCreateDialog">
      <view class="dialog-overlay" @click="showCreateDialog = false" />
      <view class="dialog-content glass">
        <text class="dialog-title">创建歌单</text>
        <input 
          class="dialog-input" 
          v-model="newPlaylistName" 
          placeholder="歌单名称"
          maxlength="30"
        />
        <view class="dialog-actions">
          <view class="dialog-btn cancel" @click="showCreateDialog = false">
            <text>取消</text>
          </view>
          <view class="dialog-btn confirm" @click="createPlaylist">
            <text>创建</text>
          </view>
        </view>
      </view>
    </view>

    <view class="action-sheet" v-if="showActionSheet" @click="showActionSheet = false">
      <view class="sheet-content" @click.stop>
        <view class="sheet-item" @click="renamePlaylist">
          <text class="icon">✏️</text>
          <text>重命名</text>
        </view>
        <view class="sheet-item" @click="sharePlaylist">
          <text class="icon">🔗</text>
          <text>分享</text>
        </view>
        <view class="sheet-item danger" @click="deletePlaylist">
          <text class="icon">🗑</text>
          <text>删除</text>
        </view>
      </view>
    </view>

    <view class="rename-dialog" v-if="showRenameDialog">
      <view class="dialog-overlay" @click="showRenameDialog = false" />
      <view class="dialog-content glass">
        <text class="dialog-title">重命名歌单</text>
        <input 
          class="dialog-input" 
          v-model="renameValue" 
          placeholder="新名称"
          maxlength="30"
        />
        <view class="dialog-actions">
          <view class="dialog-btn cancel" @click="showRenameDialog = false">
            <text>取消</text>
          </view>
          <view class="dialog-btn confirm" @click="confirmRename">
            <text>确定</text>
          </view>
        </view>
      </view>
    </view>
  </view>
</template>

<script setup lang="ts">
import { ref, onMounted } from "vue";
import { getPlaylists, createPlaylist, updatePlaylist, deletePlaylist } from "../../api/playlist";
import type { Playlist } from "../../types";

const playlists = ref<Playlist[]>([]);
const showCreateDialog = ref(false);
const showActionSheet = ref(false);
const showRenameDialog = ref(false);
const newPlaylistName = ref("");
const renameValue = ref("");
const selectedPlaylist = ref<Playlist | null>(null);

function formatPlayCount(count?: number): string {
  if (!count) return "0 次播放";
  if (count >= 10000) {
    return `${(count / 10000).toFixed(1)}万 次播放`;
  }
  return `${count} 次播放`;
}

function openPlaylist(playlist: Playlist) {
  uni.navigateTo({
    url: `/pages/playlist-detail/index?id=${playlist.id}`,
  });
}

function openMenu(playlist: Playlist) {
  selectedPlaylist.value = playlist;
  showActionSheet.value = true;
}

async function createPlaylist() {
  if (!newPlaylistName.value.trim()) {
    uni.showToast({ title: "请输入歌单名称", icon: "none" });
    return;
  }

  try {
    const playlist = await createPlaylist(newPlaylistName.value.trim());
    playlists.value.unshift(playlist);
    newPlaylistName.value = "";
    showCreateDialog.value = false;
    uni.showToast({ title: "创建成功", icon: "success" });
  } catch (error) {
    console.error("Create playlist error:", error);
    uni.showToast({ title: "创建失败", icon: "none" });
  }
}

function renamePlaylist() {
  if (selectedPlaylist.value) {
    renameValue.value = selectedPlaylist.value.name;
    showRenameDialog.value = true;
    showActionSheet.value = false;
  }
}

async function confirmRename() {
  if (!selectedPlaylist.value || !renameValue.value.trim()) {
    showRenameDialog.value = false;
    return;
  }

  try {
    await updatePlaylist(selectedPlaylist.value.id, renameValue.value.trim());
    selectedPlaylist.value.name = renameValue.value.trim();
    const index = playlists.value.findIndex(p => p.id === selectedPlaylist.value!.id);
    if (index !== -1) {
      playlists.value[index] = { ...selectedPlaylist.value };
    }
    uni.showToast({ title: "重命名成功", icon: "success" });
  } catch (error) {
    console.error("Rename playlist error:", error);
    uni.showToast({ title: "操作失败", icon: "none" });
  } finally {
    showRenameDialog.value = false;
  }
}

async function deletePlaylist() {
  if (!selectedPlaylist.value) return;

  uni.showModal({
    title: "确认删除",
    content: `确定要删除歌单「${selectedPlaylist.value.name}」吗？`,
    success: async (res) => {
      if (res.confirm) {
        try {
          await deletePlaylist(selectedPlaylist.value!.id);
          playlists.value = playlists.value.filter(p => p.id !== selectedPlaylist.value!.id);
          uni.showToast({ title: "删除成功", icon: "success" });
        } catch (error) {
          console.error("Delete playlist error:", error);
          uni.showToast({ title: "删除失败", icon: "none" });
        }
      }
      showActionSheet.value = false;
    },
  });
}

function sharePlaylist() {
  uni.showToast({ title: "分享功能开发中", icon: "none" });
  showActionSheet.value = false;
}

function importPlaylists() {
  uni.showToast({ title: "登录网易云账号即可导入", icon: "none" });
}

async function loadPlaylists() {
  try {
    const result = await getPlaylists();
    playlists.value = result.playlists;
  } catch (error) {
    console.error("Load playlists error:", error);
  }
}

onMounted(() => {
  loadPlaylists();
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

.create-btn {
  display: flex;
  align-items: center;
  gap: 8rpx;
  padding: 16rpx 32rpx;
  background: #818cf8;
  border-radius: 32rpx;

  .icon {
    font-size: 32rpx;
    color: #fff;
  }

  .text {
    font-size: 28rpx;
    font-weight: 600;
    color: #fff;
  }
}

.playlist-list {
  padding: 0 32rpx;
  display: flex;
  flex-direction: column;
  gap: 24rpx;
}

.playlist-item {
  display: flex;
  align-items: center;
  gap: 24rpx;
  padding: 24rpx;
  background: rgba(30, 41, 59, 0.4);
  border-radius: 20rpx;
}

.playlist-cover {
  width: 160rpx;
  height: 160rpx;
  border-radius: 16rpx;
  flex-shrink: 0;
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
  flex: 1;
  overflow: hidden;
}

.playlist-name {
  display: block;
  font-size: 32rpx;
  font-weight: 600;
  color: #f5f5f7;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.playlist-desc {
  display: block;
  font-size: 26rpx;
  color: #8e8e93;
  margin-top: 8rpx;
  overflow: hidden;
  text-overflow: ellipsis;
  white-space: nowrap;
}

.playlist-meta {
  display: flex;
  gap: 16rpx;
  margin-top: 12rpx;
}

.meta-item {
  font-size: 24rpx;
  color: #8e8e93;
}

.playlist-actions {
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

  .btn-secondary {
    padding: 20rpx 48rpx;
    background: transparent;
    border: 2rpx solid rgba(129, 140, 248, 0.5);
    border-radius: 48rpx;

    text {
      font-size: 28rpx;
      color: #818cf8;
    }
  }
}

.create-dialog,
.rename-dialog {
  position: fixed;
  top: 0;
  left: 0;
  right: 0;
  bottom: 0;
  z-index: 10000;
}

.dialog-overlay {
  position: absolute;
  top: 0;
  left: 0;
  right: 0;
  bottom: 0;
  background: rgba(0, 0, 0, 0.6);
}

.dialog-content {
  position: absolute;
  bottom: 0;
  left: 0;
  right: 0;
  background: rgba(30, 41, 59, 0.98);
  border-radius: 32rpx 32rpx 0 0;
  padding: 48rpx;
  padding-bottom: calc(48rpx + env(safe-area-inset-bottom));
}

.glass {
  backdrop-filter: blur(40px) saturate(180%);
}

.dialog-title {
  display: block;
  font-size: 36rpx;
  font-weight: 700;
  color: #f5f5f7;
  margin-bottom: 32rpx;
  text-align: center;
}

.dialog-input {
  width: 100%;
  padding: 24rpx 32rpx;
  background: rgba(255, 255, 255, 0.1);
  border-radius: 16rpx;
  font-size: 30rpx;
  color: #f5f5f7;
  margin-bottom: 32rpx;
}

.dialog-actions {
  display: flex;
  gap: 24rpx;
}

.dialog-btn {
  flex: 1;
  padding: 24rpx;
  text-align: center;
  border-radius: 16rpx;

  &.cancel {
    background: rgba(255, 255, 255, 0.1);
    text {
      font-size: 30rpx;
      color: #8e8e93;
    }
  }

  &.confirm {
    background: #818cf8;
    text {
      font-size: 30rpx;
      font-weight: 600;
      color: #fff;
    }
  }
}

.action-sheet {
  position: fixed;
  top: 0;
  left: 0;
  right: 0;
  bottom: 0;
  z-index: 10000;
  background: rgba(0, 0, 0, 0.6);
  display: flex;
  align-items: flex-end;
}

.sheet-content {
  width: 100%;
  background: rgba(30, 41, 59, 0.98);
  border-radius: 32rpx 32rpx 0 0;
  padding: 24rpx 0;
  padding-bottom: calc(24rpx + env(safe-area-inset-bottom));
}

.sheet-item {
  display: flex;
  align-items: center;
  gap: 24rpx;
  padding: 32rpx 48rpx;

  &.danger text {
    color: #ef4444;
  }

  .icon {
    font-size: 36rpx;
  }

  text {
    font-size: 32rpx;
    color: #f5f5f7;
  }
}
</style>
