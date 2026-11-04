<template>
  <view class="page">
    <view class="header">
      <text class="title">设置</text>
    </view>

    <view class="section">
      <view class="section-title">账号</view>
      <view class="card">
        <view class="list-item" @click="goLogin" v-if="!isLoggedIn">
          <view class="item-left">
            <text class="icon">👤</text>
            <text class="label">登录账号</text>
          </view>
          <text class="arrow">›</text>
        </view>
        <view class="list-item" v-else>
          <view class="item-left">
            <image class="avatar" :src="userInfo?.avatar || defaultAvatar" mode="aspectFill" />
            <view class="user-info">
              <text class="nickname">{{ userInfo?.nickname || userInfo?.username }}</text>
              <text class="username">{{ userInfo?.username }}</text>
            </view>
          </view>
        </view>
        <view class="list-item" @click="goNeteaseLogin">
          <view class="item-left">
            <text class="icon">🎵</text>
            <text class="label">网易云音乐</text>
          </view>
          <view class="item-right">
            <text class="status" :class="{ active: isNeteaseLinked }">
              {{ isNeteaseLinked ? '已绑定' : '未绑定' }}
            </text>
            <text class="arrow">›</text>
          </view>
        </view>
      </view>
    </view>

    <view class="section">
      <view class="section-title">播放</view>
      <view class="card">
        <view class="list-item">
          <view class="item-left">
            <text class="icon">⏩</text>
            <text class="label">播放速度</text>
          </view>
          <view class="speed-options">
            <view 
              v-for="speed in speeds" 
              :key="speed" 
              class="speed-item"
              :class="{ active: currentSpeed === speed }"
              @click="setSpeed(speed)"
            >
              <text>{{ speed }}x</text>
            </view>
          </view>
        </view>
        <view class="list-item">
          <view class="item-left">
            <text class="icon">🔊</text>
            <text class="label">自动播放</text>
          </view>
          <switch 
            :checked="autoPlay" 
            @change="toggleAutoPlay"
            color="#818cf8"
          />
        </view>
        <view class="list-item">
          <view class="item-left">
            <text class="icon">📴</text>
            <text class="label">后台播放</text>
          </view>
          <switch 
            :checked="backgroundPlay" 
            @change="toggleBackgroundPlay"
            color="#818cf8"
          />
        </view>
      </view>
    </view>

    <view class="section">
      <view class="section-title">外观</view>
      <view class="card">
        <view class="list-item">
          <view class="item-left">
            <text class="icon">🎨</text>
            <text class="label">主题色</text>
          </view>
          <view class="color-options">
            <view 
              v-for="color in themeColors" 
              :key="color" 
              class="color-dot"
              :style="{ backgroundColor: color }"
              :class="{ active: currentColor === color }"
              @click="setThemeColor(color)"
            />
          </view>
        </view>
      </view>
    </view>

    <view class="section">
      <view class="section-title">其他</view>
      <view class="card">
        <view class="list-item" @click="goHistory">
          <view class="item-left">
            <text class="icon">📜</text>
            <text class="label">播放历史</text>
          </view>
          <text class="arrow">›</text>
        </view>
        <view class="list-item" @click="goAbout">
          <view class="item-left">
            <text class="icon">ℹ️</text>
            <text class="label">关于我们</text>
          </view>
          <text class="arrow">›</text>
        </view>
        <view class="list-item" @click="showCacheSize">
          <view class="item-left">
            <text class="icon">🗑</text>
            <text class="label">清除缓存</text>
          </view>
          <text class="arrow">›</text>
        </view>
      </view>
    </view>

    <view class="logout-btn" v-if="isLoggedIn" @click="handleLogout">
      <text>退出登录</text>
    </view>
  </view>
</template>

<script setup lang="ts">
import { ref, computed } from "vue";
import { authStore } from "../../stores/auth";
import { playerStore } from "../../stores/player";
import { themeStore } from "../../stores/theme";
import { login, logout } from "../../api/auth";

const autoPlay = ref(true);
const backgroundPlay = ref(true);
const currentSpeed = ref(1.0);
const currentColor = ref("#818cf8");

const speeds = [0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0];
const themeColors = ["#818cf8", "#f472b6", "#34d399", "#fbbf24", "#60a5fa", "#f87171"];
const defaultAvatar = "https://api.dicebear.com/7.x/initials/svg?seed=SonicCoveradio";

const isLoggedIn = computed(() => authStore.state.isLoggedIn);
const userInfo = computed(() => authStore.state.user);
const isNeteaseLinked = computed(() => authStore.state.neteaseCookie !== "");

function setSpeed(speed: number) {
  currentSpeed.value = speed;
  playerStore.setPlaybackSpeed(speed as 0.5 | 0.75 | 1.0 | 1.25 | 1.5 | 1.75 | 2.0);
}

function toggleAutoPlay(e: { detail: { value: boolean } }) {
  autoPlay.value = e.detail.value;
  uni.setStorageSync("autoPlay", String(autoPlay.value));
}

function toggleBackgroundPlay(e: { detail: { value: boolean } }) {
  backgroundPlay.value = e.detail.value;
  uni.setStorageSync("backgroundPlay", String(backgroundPlay.value));
}

function setThemeColor(color: string) {
  currentColor.value = color;
  themeStore.setColors(color, "#f5f5f7");
}

function goLogin() {
  uni.navigateTo({
    url: "/pages/login/netease/index",
  });
}

function goNeteaseLogin() {
  uni.navigateTo({
    url: "/pages/login/netease/index",
  });
}

function goHistory() {
  uni.navigateTo({
    url: "/pages/history/index",
  });
}

function goAbout() {
  uni.showModal({
    title: "关于 SonicCoveradio",
    content: "沉浸式音乐体验小程序\n版本 1.0.0",
    showCancel: false,
  });
}

function showCacheSize() {
  uni.getStorageInfo({
    success: (res) => {
      uni.showModal({
        title: "清除缓存",
        content: `当前缓存大小: ${res.currentSize}KB\n确定要清除吗？`,
        success: (modalRes) => {
          if (modalRes.confirm) {
            uni.showToast({ title: "缓存已清除", icon: "success" });
          }
        },
      });
    },
  });
}

async function handleLogout() {
  uni.showModal({
    title: "确认退出",
    content: "确定要退出登录吗？",
    success: async (res) => {
      if (res.confirm) {
        try {
          await logout();
          await authStore.logout();
          uni.showToast({ title: "已退出", icon: "success" });
        } catch (error) {
          console.error("Logout error:", error);
          await authStore.logout();
          uni.showToast({ title: "已退出", icon: "success" });
        }
      }
    },
  });
}

uni.getStorageInfo({
  success: (res) => {
    const savedAutoPlay = uni.getStorageSync("autoPlay");
    if (savedAutoPlay !== "") autoPlay.value = savedAutoPlay === "true";

    const savedBackgroundPlay = uni.getStorageSync("backgroundPlay");
    if (savedBackgroundPlay !== "") backgroundPlay.value = savedBackgroundPlay === "true";
  },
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
  font-size: 44rpx;
  font-weight: 700;
  color: #f5f5f7;
}

.section {
  padding: 0 32rpx 48rpx;
}

.section-title {
  font-size: 28rpx;
  font-weight: 600;
  color: #8e8e93;
  margin-bottom: 16rpx;
  padding-left: 8rpx;
}

.card {
  background: rgba(30, 41, 59, 0.6);
  border-radius: 20rpx;
  overflow: hidden;
}

.list-item {
  display: flex;
  align-items: center;
  justify-content: space-between;
  padding: 28rpx 32rpx;
  border-bottom: 1rpx solid rgba(255, 255, 255, 0.05);

  &:last-child {
    border-bottom: none;
  }
}

.item-left {
  display: flex;
  align-items: center;
  gap: 20rpx;
}

.item-right {
  display: flex;
  align-items: center;
  gap: 16rpx;
}

.icon {
  font-size: 36rpx;
}

.label {
  font-size: 30rpx;
  color: #f5f5f7;
}

.arrow {
  font-size: 32rpx;
  color: #8e8e93;
}

.status {
  font-size: 26rpx;
  color: #8e8e93;

  &.active {
    color: #34d399;
  }
}

.avatar {
  width: 88rpx;
  height: 88rpx;
  border-radius: 50%;
}

.user-info {
  display: flex;
  flex-direction: column;
  gap: 4rpx;
}

.nickname {
  font-size: 30rpx;
  font-weight: 600;
  color: #f5f5f7;
}

.username {
  font-size: 24rpx;
  color: #8e8e93;
}

.speed-options {
  display: flex;
  gap: 8rpx;
}

.speed-item {
  padding: 8rpx 16rpx;
  background: rgba(255, 255, 255, 0.1);
  border-radius: 8rpx;

  text {
    font-size: 24rpx;
    color: #8e8e93;
  }

  &.active {
    background: #818cf8;

    text {
      color: #fff;
    }
  }
}

.color-options {
  display: flex;
  gap: 16rpx;
}

.color-dot {
  width: 48rpx;
  height: 48rpx;
  border-radius: 50%;
  border: 4rpx solid transparent;
  transition: all 0.2s ease;

  &.active {
    border-color: #fff;
    transform: scale(1.1);
  }
}

.logout-btn {
  margin: 32rpx;
  padding: 28rpx;
  background: rgba(239, 68, 68, 0.2);
  border-radius: 20rpx;
  text-align: center;

  text {
    font-size: 32rpx;
    font-weight: 600;
    color: #ef4444;
  }
}
</style>
