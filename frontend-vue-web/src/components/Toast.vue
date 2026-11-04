<script setup>
import { ref, watch } from 'vue'

const visible = ref(false)
const message = ref('')
const type = ref('info') // info | success | error

let timer = null

function show(msg, t = 'info', duration = 2500) {
  clearTimeout(timer)
  message.value = msg
  type.value = t
  visible.value = true
  timer = setTimeout(() => { visible.value = false }, duration)
}

// 挂载到 window 供全局调用
if (typeof window !== 'undefined') {
  window.$toast = show
}
</script>

<template>
  <transition name="toast">
    <div v-if="visible" :class="['toast', type]">
      <span class="toast-icon">
        <svg v-if="type === 'success'" width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.5"><polyline points="20 6 9 17 4 12"/></svg>
        <svg v-else-if="type === 'error'" width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="10"/><line x1="15" y1="9" x2="9" y2="15"/><line x1="9" y1="9" x2="15" y2="15"/></svg>
        <svg v-else width="16" height="16" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2"><circle cx="12" cy="12" r="10"/><line x1="12" y1="16" x2="12" y2="12"/><line x1="12" y1="8" x2="12.01" y2="8"/></svg>
      </span>
      {{ message }}
    </div>
  </transition>
</template>

<style lang="scss" scoped>
.toast {
  position: fixed;
  top: 80px;
  left: 50%;
  transform: translateX(-50%);
  z-index: 9999;
  display: flex;
  align-items: center;
  gap: 8px;
  padding: 10px 20px;
  border-radius: var(--radius-full);
  backdrop-filter: blur(20px);
  font-size: 13px;
  font-weight: 500;
  box-shadow: 0 4px 24px rgba(0,0,0,0.2);
  &.info    { background: rgba(30,30,40,0.9); color: var(--color-text-primary); border: 1px solid var(--color-border); }
  &.success { background: rgba(34,197,94,0.15); color: #22c55e; border: 1px solid rgba(34,197,94,0.3); }
  &.error   { background: rgba(244,63,94,0.15); color: #f43f5e; border: 1px solid rgba(244,63,94,0.3); }
}
.toast-icon { display: flex; }
.toast-enter-active { transition: all 0.25s ease; }
.toast-leave-active { transition: all 0.2s ease; }
.toast-enter-from { opacity: 0; transform: translateX(-50%) translateY(-12px); }
.toast-leave-to { opacity: 0; transform: translateX(-50%) translateY(-8px); }
</style>
