<template>
  <view class="page">
    <view class="header">
      <view class="back-btn" @click="goBack">
        <text class="icon">‹</text>
      </view>
    </view>

    <view class="content">
      <view class="logo-section">
        <view class="logo">
          <text class="logo-icon">🎵</text>
        </view>
        <text class="app-name">SonicCoveradio</text>
        <text class="app-slogan">沉浸式音乐体验</text>
      </view>

      <view class="login-section">
        <view class="netease-login">
          <view class="netease-btn" @click="handleNeteaseLogin">
            <image class="netease-logo" src="https://music.163.com/favicon.ico" mode="aspectFit" />
            <view class="netease-info">
              <text class="netease-title">登录网易云音乐</text>
              <text class="netease-desc">导入你的账号和歌单</text>
            </view>
            <text class="arrow">›</text>
          </view>
        </view>

        <view class="divider">
          <view class="line" />
          <text class="divider-text">其他登录方式</text>
          <view class="line" />
        </view>

        <view class="other-login">
          <view class="login-options">
            <view class="option-item" @click="handleQRCodeLogin">
              <view class="option-icon qrcode">
                <text>📱</text>
              </view>
              <text class="option-text">扫码登录</text>
            </view>
            <view class="option-item" @click="handlePhoneLogin">
              <view class="option-icon phone">
                <text>📱</text>
              </view>
              <text class="option-text">手机号</text>
            </view>
          </view>
        </view>

        <view class="agreement">
          <view class="checkbox" :class="{ checked: agreed }" @click="toggleAgree">
            <text v-if="agreed" class="check-icon">✓</text>
          </view>
          <view class="agreement-text">
            <text class="text">登录即表示同意</text>
            <text class="link">《用户协议》</text>
            <text class="text">和</text>
            <text class="link">《隐私政策》</text>
          </view>
        </view>
      </view>
      <view class="tips">
        <text class="tip-text">💡 提示：登录后可以同步你的收藏、歌单和播放历史</text>
      </view>
      <view class="version">
        <text class="version-text">v1.0.0</text>
      </view>
      <view v-if="showQRCodeModal" class="qrcode-modal">
        <view class="modal-overlay" @click="showQRCodeModal = false" />
        <view class="modal-content">
          <text class="modal-title">扫码登录</text>
          <view class="qrcode-container">
            <view class="qrcode-placeholder">
              <text class="qrcode-icon">📷</text>
              <text class="qrcode-text">打开网易云音乐<br/>扫一扫登录</text>
            </view>
          </view>
          <view class="refresh-btn" @click="refreshQRCode">
            <text>刷新二维码</text>
          </view>
          <view class="close-btn" @click="showQRCodeModal = false">
            <text>关闭</text>
          </view>
        </view>
      </view>
    </view>
  </view>
</template>

<script setup lang="ts">
import { ref } from "vue";
import { neteaseLogin } from "../../api/auth";
import { authStore } from "../../stores/auth";

const agreed = ref(false);
const showQRCodeModal = ref(false);

function toggleAgree() {
  agreed.value = !agreed.value;
}

function goBack() {
  uni.navigateBack();
}

async function handleNeteaseLogin() {
  if (!agreed.value) {
    uni.showToast({ title: "请先同意用户协议", icon: "none" });
    return;
  }

  uni.showLoading({ title: "正在跳转..." });
  
  try {
    uni.navigateTo({
      url: "/pages/login/netease/webview",
      fail: () => {
        uni.hideLoading();
        handleQRCodeLogin();
      },
    });
  } catch (error) {
    uni.hideLoading();
    console.error("Netease login error:", error);
    handleQRCodeLogin();
  }
}

function handleQRCodeLogin() {
  showQRCodeModal.value = true;
}

function handlePhoneLogin() {
  uni.showToast({ title: "手机号登录开发中", icon: "none" });
}

function refreshQRCode() {
  uni.showToast({ title: "已刷新", icon: "none" });
}
</script>

<style lang="scss" scoped>
.page {
  min-height: 100vh;
  background: linear-gradient(180deg, #1a1a2e 0%, #000000 100%);
}

.header {
  padding: 100rpx 32rpx 0;
}

.back-btn {
  width: 64rpx;
  height: 64rpx;
  display: flex;
  align-items: center;
  justify-content: center;
  background: rgba(255, 255, 255, 0.1);
  border-radius: 50%;

  .icon {
    font-size: 48rpx;
    color: #f5f5f7;
  }
}

.content {
  padding: 64rpx 48rpx;
}

.logo-section {
  display: flex;
  flex-direction: column;
  align-items: center;
  margin-bottom: 80rpx;
}

.logo {
  width: 160rpx;
  height: 160rpx;
  background: linear-gradient(135deg, #818cf8, #f472b6);
  border-radius: 40rpx;
  display: flex;
  align-items: center;
  justify-content: center;
  margin-bottom: 32rpx;
  box-shadow: 0 16rpx 48rpx rgba(129, 140, 248, 0.4);
}

.logo-icon {
  font-size: 80rpx;
}

.app-name {
  font-size: 48rpx;
  font-weight: 700;
  color: #f5f5f7;
  margin-bottom: 8rpx;
}

.app-slogan {
  font-size: 28rpx;
  color: #8e8e93;
}

.login-section {
  margin-bottom: 48rpx;
}

.netease-login {
  margin-bottom: 48rpx;
}

.netease-btn {
  display: flex;
  align-items: center;
  gap: 24rpx;
  padding: 32rpx;
  background: rgba(30, 41, 59, 0.8);
  border-radius: 24rpx;
  border: 2rpx solid rgba(255, 255, 255, 0.1);
}

.netease-logo {
  width: 64rpx;
  height: 64rpx;
  border-radius: 12rpx;
}

.netease-info {
  flex: 1;
}

.netease-title {
  display: block;
  font-size: 32rpx;
  font-weight: 600;
  color: #f5f5f7;
}

.netease-desc {
  display: block;
  font-size: 26rpx;
  color: #8e8e93;
  margin-top: 4rpx;
}

.arrow {
  font-size: 32rpx;
  color: #8e8e93;
}

.divider {
  display: flex;
  align-items: center;
  gap: 24rpx;
  margin-bottom: 32rpx;
}

.line {
  flex: 1;
  height: 1rpx;
  background: rgba(255, 255, 255, 0.1);
}

.divider-text {
  font-size: 26rpx;
  color: #8e8e93;
}

.other-login {
  margin-bottom: 64rpx;
}

.login-options {
  display: flex;
  justify-content: center;
  gap: 64rpx;
}

.option-item {
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 16rpx;
}

.option-icon {
  width: 88rpx;
  height: 88rpx;
  display: flex;
  align-items: center;
  justify-content: center;
  background: rgba(255, 255, 255, 0.1);
  border-radius: 50%;

  text {
    font-size: 40rpx;
  }
}

.option-icon.qrcode {
  background: rgba(52, 211, 153, 0.2);
}

.option-icon.phone {
  background: rgba(129, 140, 248, 0.2);
}

.option-text {
  font-size: 26rpx;
  color: #8e8e93;
}

.agreement {
  display: flex;
  align-items: flex-start;
  gap: 12rpx;
}

.checkbox {
  width: 36rpx;
  height: 36rpx;
  border: 2rpx solid #8e8e93;
  border-radius: 50%;
  display: flex;
  align-items: center;
  justify-content: center;
  flex-shrink: 0;
  margin-top: 4rpx;

  &.checked {
    background: #818cf8;
    border-color: #818cf8;
  }
}

.check-icon {
  font-size: 24rpx;
  color: #fff;
}

.agreement-text {
  font-size: 24rpx;
  color: #8e8e93;
  line-height: 1.6;

  .text {
    color: #8e8e93;
  }

  .link {
    color: #818cf8;
  }
}

.tips {
  display: flex;
  justify-content: center;
  margin-bottom: 64rpx;
}

.tip-text {
  font-size: 26rpx;
  color: #8e8e93;
  text-align: center;
}

.version {
  position: fixed;
  bottom: 64rpx;
  left: 0;
  right: 0;
  text-align: center;
}

.version-text {
  font-size: 24rpx;
  color: #4b5563;
}

.qrcode-modal {
  position: fixed;
  top: 0;
  left: 0;
  right: 0;
  bottom: 0;
  z-index: 10000;
  display: flex;
  align-items: center;
  justify-content: center;
}

.modal-overlay {
  position: absolute;
  top: 0;
  left: 0;
  right: 0;
  bottom: 0;
  background: rgba(0, 0, 0, 0.8);
}

.modal-content {
  position: relative;
  background: rgba(30, 41, 59, 0.98);
  border-radius: 32rpx;
  padding: 48rpx;
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 32rpx;
  width: 600rpx;
}

.modal-title {
  font-size: 36rpx;
  font-weight: 700;
  color: #f5f5f7;
}

.qrcode-container {
  width: 400rpx;
  height: 400rpx;
  background: #fff;
  border-radius: 24rpx;
  display: flex;
  align-items: center;
  justify-content: center;
}

.qrcode-placeholder {
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 24rpx;
}

.qrcode-icon {
  font-size: 80rpx;
}

.qrcode-text {
  font-size: 28rpx;
  color: #374151;
  text-align: center;
  line-height: 1.5;
}

.refresh-btn {
  padding: 20rpx 48rpx;
  background: rgba(129, 140, 248, 0.2);
  border-radius: 32rpx;

  text {
    font-size: 28rpx;
    color: #818cf8;
  }
}

.close-btn {
  text {
    font-size: 28rpx;
    color: #8e8e93;
  }
}
</style>
