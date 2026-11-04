import { defineStore } from 'pinia'
import { ref } from 'vue'
import { usePlayerStore } from '@/store/player'
import { pushSync, pollSync, resumeSync, listDevices } from '@/api/modules/sync'
import { useToast } from '@/composables/useToast'
import type { SyncState, DeviceInfo } from '@/types'

const OFFLINE_QUEUE_KEY = 'sync_offline_queue'
const POLL_INTERVAL_MS = 5000
const PUSH_DEBOUNCE_MS = 2000

// 模块级（非响应式）变量——确保全局唯一，避免多实例多连接
let pollTimer: ReturnType<typeof setInterval> | null = null
let ws: WebSocket | null = null
let wsReconnectTimer: ReturnType<typeof setTimeout> | null = null
let wsReconnectAttempts = 0
const MAX_RECONNECT_DELAY = 60000
const BASE_RECONNECT_DELAY = 1000
let pushDebounceTimer: ReturnType<typeof setTimeout> | null = null
let lastPushState: SyncState | null = null
let unsubPlayer: Array<() => void> = []
let isInitialized = false
let onlineHandler: (() => void) | null = null
let offlineHandler: (() => void) | null = null

export const useSyncStore = defineStore('sync', () => {
  const player = usePlayerStore()

  // 响应式状态——组件直接从 store 读取（替代 window 事件广播）
  const deviceId = ref('')
  const deviceName = ref('')
  const syncEnabled = ref(true)
  const isOnline = ref(navigator.onLine)
  const remoteState = ref<SyncState | null>(null)
  const pendingResume = ref<SyncState | null>(null)
  const devices = ref<DeviceInfo[]>([])

  function generateDeviceId(): void {
    let id = localStorage.getItem('sync_device_id')
    if (!id) {
      id = 'web-' + Math.random().toString(36).substring(2, 15) + Date.now().toString(36)
      localStorage.setItem('sync_device_id', id)
    }
    deviceId.value = id
    deviceName.value = navigator.userAgent.substring(0, 64)
  }

  function enqueueOffline(state: SyncState): void {
    const queue = JSON.parse(localStorage.getItem(OFFLINE_QUEUE_KEY) || '[]')
    queue.push(state)
    if (queue.length > 20) queue.shift()
    localStorage.setItem(OFFLINE_QUEUE_KEY, JSON.stringify(queue))
  }

  async function flushOfflineQueue(): Promise<void> {
    const queue = JSON.parse(localStorage.getItem(OFFLINE_QUEUE_KEY) || '[]')
    if (queue.length === 0) return

    for (let i = 0; i < queue.length; i++) {
      try {
        await pushSync(queue[i])
      } catch (e) {
        localStorage.setItem(OFFLINE_QUEUE_KEY, JSON.stringify(queue.slice(i)))
        return
      }
    }
    localStorage.removeItem(OFFLINE_QUEUE_KEY)
    // 延迟调用 useToast 以确保 window.toast 已挂载
    useToast().success('同步已恢复')
  }

  async function pushState(): Promise<void> {
    if (!syncEnabled.value) return

    const song = player.current
    if (!song) return

    const newState: SyncState = {
      musicId: song.musicId || song.sourceId,
      positionMs: isNaN(player.currentTime) ? 0 : Math.round(player.currentTime * 1000),
      durationMs: isNaN(player.duration) ? 0 : Math.round(player.duration * 1000),
      isPlaying: player.isPlaying,
      playMode: player.playMode,
      deviceId: deviceId.value,
      deviceName: deviceName.value,
      platform: 'web',
      musicName: song.name,
      artist: song.artist,
      coverUrl: song.coverUrl,
      clientTimestamp: Date.now()
    }

    if (lastPushState &&
        lastPushState.musicId === newState.musicId &&
        lastPushState.isPlaying === newState.isPlaying &&
        Math.abs(lastPushState.positionMs - newState.positionMs) < 2000) {
      return
    }

    lastPushState = newState

    if (!isOnline.value) {
      enqueueOffline(newState)
      return
    }

    try {
      await pushSync(newState)
    } catch (e) {
      const error = e as { response?: { data?: { code: number; msg: string } } }
      if (error.response?.data?.code === 40901 || error.response?.data?.msg === 'version_conflict') {
        console.warn('[Sync] push rejected due to version conflict, fetching latest state')
        await pollRemoteState()
        return
      }
      console.error('[Sync] push failed:', JSON.stringify(error.response?.data), (e as Error).message)
      enqueueOffline(newState)
    }
  }

  async function pollRemoteState(): Promise<void> {
    if (!syncEnabled.value) return

    try {
      const state = await pollSync()
      if (state && state.activeDeviceId !== deviceId.value) {
        // 直接更新 store 状态——组件 watch remoteState 即可
        remoteState.value = state
      }
    } catch (e) {
      console.warn('[Sync] poll failed:', (e as Error).message)
    }
  }

  async function checkResume(): Promise<void> {
    if (!syncEnabled.value) return

    try {
      const state = await resumeSync(deviceId.value)
      if (state && state.musicId) {
        // 直接更新 store 状态——组件 watch pendingResume 即可
        pendingResume.value = state
      }
    } catch (e) {
      console.warn('[Sync] resume check failed:', (e as Error).message)
    }
  }

  async function fetchDevices(): Promise<void> {
    try {
      devices.value = await listDevices()
    } catch (e) {
      console.warn('[Sync] fetch devices failed:', (e as Error).message)
    }
  }

  function handleRemoteState(state: SyncState | null): void {
    if (!state || !state.musicId) return
    if (state.activeDeviceId === deviceId.value) return
    // 直接更新 store 状态——替代 window.dispatchEvent
    remoteState.value = state
  }

  function connectWebSocket(): void {
    if (!syncEnabled.value) return
    if (ws) return

    const token = localStorage.getItem('accessToken')
    if (!token) return

    const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:'
    const wsUrl = `${protocol}//${window.location.host}/api/ws/sync?token=${token}&deviceId=${deviceId.value}`

    ws = new WebSocket(wsUrl)

    ws.onopen = () => {
      console.info('[Sync] WebSocket connected')
      wsReconnectAttempts = 0
    }

    ws.onmessage = (event: MessageEvent) => {
      try {
        const data = JSON.parse(event.data)
        if (data.type === 'state_changed') {
          handleRemoteState(data.data as SyncState)
        }
      } catch (e) {
        console.warn('[Sync] WS message parse error:', e)
      }
    }

    ws.onclose = () => {
      console.info('[Sync] WebSocket closed')
      ws = null
      scheduleReconnect()
    }

    ws.onerror = (e: Event) => {
      console.error('[Sync] WS error:', e)
    }
  }

  function scheduleReconnect(): void {
    if (!syncEnabled.value) return
    if (wsReconnectTimer) {
      clearTimeout(wsReconnectTimer)
    }
    const delay = Math.min(
      BASE_RECONNECT_DELAY * Math.pow(2, wsReconnectAttempts),
      MAX_RECONNECT_DELAY
    ) + Math.random() * 1000
    wsReconnectAttempts++
    console.info(`[Sync] Reconnecting WebSocket in ${Math.round(delay)}ms (attempt ${wsReconnectAttempts})`)
    wsReconnectTimer = setTimeout(connectWebSocket, delay)
  }

  function disconnectWebSocket(): void {
    if (ws) {
      ws.close()
      ws = null
    }
    if (wsReconnectTimer) {
      clearTimeout(wsReconnectTimer)
      wsReconnectTimer = null
    }
  }

  function start(): () => void {
    if (!syncEnabled.value) return () => {}

    const token = localStorage.getItem('accessToken')
    if (!token) {
      console.warn('[Sync] start() skipped: no accessToken')
      return () => {}
    }

    // 幂等保护：避免重复启动定时器
    if (pollTimer) {
      clearInterval(pollTimer)
    }
    pollTimer = setInterval(pollRemoteState, POLL_INTERVAL_MS)
    checkResume()
    fetchDevices()
    connectWebSocket()

    const handleTimeUpdate = (): void => {
      if (pushDebounceTimer) clearTimeout(pushDebounceTimer)
      pushDebounceTimer = setTimeout(pushState, PUSH_DEBOUNCE_MS)
    }

    const handlePlayPause = (): void => {
      pushState()
    }

    // 清理旧的 player 订阅后再注册
    unsubPlayer.forEach(fn => fn())
    unsubPlayer = []

    if (player.on) {
      player.on('stateChange', handleTimeUpdate)
      player.on('play', handlePlayPause)
      player.on('pause', handlePlayPause)
      unsubPlayer = [
        () => player.off?.('stateChange', handleTimeUpdate),
        () => player.off?.('play', handlePlayPause),
        () => player.off?.('pause', handlePlayPause),
      ]
    }

    return () => {
      unsubPlayer.forEach(fn => fn())
      unsubPlayer = []
    }
  }

  function stop(): void {
    if (pollTimer) {
      clearInterval(pollTimer)
      pollTimer = null
    }
    if (pushDebounceTimer) {
      clearTimeout(pushDebounceTimer)
      pushDebounceTimer = null
    }
    unsubPlayer.forEach(fn => fn())
    unsubPlayer = []
    disconnectWebSocket()
  }

  function handleOnline(): void {
    isOnline.value = true
    flushOfflineQueue()
    connectWebSocket()
  }

  function handleOffline(): void {
    isOnline.value = false
    disconnectWebSocket()
  }

  /**
   * 幂等初始化：生成 deviceId 并注册 online/offline 全局监听。
   * 多次调用安全（由 useSync 在 onMounted 中触发）。
   */
  function init(): void {
    if (isInitialized) return
    isInitialized = true
    generateDeviceId()
    onlineHandler = handleOnline
    offlineHandler = handleOffline
    window.addEventListener('online', onlineHandler)
    window.addEventListener('offline', offlineHandler)
  }

  /**
   * 完全销毁：仅供应用级卸载使用，组件不应调用。
   */
  function destroy(): void {
    stop()
    if (onlineHandler) {
      window.removeEventListener('online', onlineHandler)
      onlineHandler = null
    }
    if (offlineHandler) {
      window.removeEventListener('offline', offlineHandler)
      offlineHandler = null
    }
    isInitialized = false
    remoteState.value = null
    pendingResume.value = null
    devices.value = []
  }

  return {
    // state
    deviceId,
    deviceName,
    syncEnabled,
    isOnline,
    remoteState,
    pendingResume,
    devices,
    // actions
    init,
    start,
    stop,
    pushState,
    checkResume,
    fetchDevices,
    destroy
  }
})
