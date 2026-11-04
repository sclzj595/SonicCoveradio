<template>
  <view class="toast-wrapper" v-if="visible">
    <view class="toast" :class="type">
      <text class="icon">{{ icon }}</text>
      <text class="message">{{ message }}</text>
    </view>
  </view>
</template>

<script setup lang="ts">
import { ref, computed } from "vue";

const props = defineProps<{
  visible: boolean;
  message: string;
  type?: "success" | "error" | "info" | "warning";
}>();

const icon = computed(() => {
  switch (props.type) {
    case "success": return "✓";
    case "error": return "✕";
    case "warning": return "⚠";
    default: return "ℹ";
  }
});
</script>

<style lang="scss" scoped>
.toast-wrapper {
  position: fixed;
  top: 50%;
  left: 50%;
  transform: translate(-50%, -50%);
  z-index: 9999;
  animation: fadeIn 0.2s ease;
}

@keyframes fadeIn {
  from {
    opacity: 0;
    transform: translate(-50%, -60%);
  }
  to {
    opacity: 1;
    transform: translate(-50%, -50%);
  }
}

.toast {
  display: flex;
  align-items: center;
  gap: 16rpx;
  padding: 24rpx 40rpx;
  background: rgba(30, 41, 59, 0.95);
  backdrop-filter: blur(20px);
  border-radius: 16rpx;
  box-shadow: 0 8rpx 32rpx rgba(0, 0, 0, 0.4);

  &.success {
    background: rgba(34, 197, 94, 0.95);
  }

  &.error {
    background: rgba(239, 68, 68, 0.95);
  }

  &.warning {
    background: rgba(245, 158, 11, 0.95);
  }
}

.icon {
  font-size: 36rpx;
  color: #fff;
  font-weight: bold;
}

.message {
  font-size: 28rpx;
  color: #fff;
}
</style>
