import { onMounted } from 'vue'
import { useSyncStore } from '@/store/sync'

/**
 * useSync - 薄包装层，向后兼容。
 *
 * M-7 修复：底层已迁移至 Pinia store 单例，所有状态、WebSocket 连接、
 * 定时器均为全局唯一，多次调用 useSync() 不会创建多份资源。
 *
 * M-11 修复：状态变更通过 store 的响应式 state（remoteState / pendingResume）
 * 广播，组件应直接 watch 这些 state，不再监听 window 事件。
 *
 * 生命周期管理：
 * - onMounted: 幂等调用 store.init()（生成 deviceId + 注册 online/offline 监听）
 * - onUnmounted: 不做销毁（store 单例生命周期与 App 相同）
 *   组件如需停止同步，应显式调用 store.stop()
 *
 * 返回 store 实例，调用方可直接解构 state 或调用 actions，
 * 例如：const sync = useSync(); sync.start(); sync.stop();
 */
export function useSync(): ReturnType<typeof useSyncStore> {
  const store = useSyncStore()

  // 幂等初始化：在组件挂载时确保 deviceId 与全局事件监听已就绪
  onMounted(() => {
    store.init()
  })

  return store
}
