$content = @"
import { ref, onMounted, onUnmounted } from 'vue'
import { usePlayerStore } from '@/store/player'
import { pushSync, pollSync, resumeSync, listDevices } from '@/api/modules/sync'
import { useToast } from '@/composables/useToast'

const OFFLINE_QUEUE_KEY = 'sync_offline_queue'
const POLL_INTERVAL_MS = 5000
const PUSH_DEBOUNCE_MS = 2000

export function useSync() {
  const toast = useToast()
  const player = usePlayerStore()

  const deviceId = ref('')
  const deviceName = ref('')
  const syncEnabled = ref(true)
  const isOnline = ref(navigator.onLine)
  const remoteState = ref(null)
  const pendingResume = ref(null)
  const devices = ref([])

  let pollTimer = null
  let ws = null
  let wsReconnectTimer = null
  let pushDebounceTimer = null
  let lastPushState = null

  function generateDeviceId() {
    let id = localStorage.getItem('sync_device_id')
    if (!id) {
      id = 'web-' + Math.random().toString(36).substring(2, 15) + Date.now().toString(36)
      localStorage.setItem('sync_device_id', id)
    }
    deviceId.value = id
    deviceName.value = navigator.userAgent.substring(0, 64)
  }

  async function pushState() {
    if (!syncEnabled.value) return

    const song = player.current
    if (!song) return

    const newState = {
      musicId: song.musicId || song.sourceId,
      positionMs: Math.round(player.currentTime * 1000),
      durationMs: Math.round(player.duration * 1000),
      isPlaying: player.isPlaying,
      playMode: player.playMode,
      deviceId: deviceId.value,
      deviceName: deviceName.value,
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
      enqueueOffline(newState)
      console.warn('[Sync] push failed, enqueued:', e.message)
    }
  }

  function enqueueOffline(state) {
    const queue = JSON.parse(localStorage.getItem(OFFLINE_QUEUE_KEY) || '[]')
    queue.push(state)
    if (queue.length > 20) queue.shift()
    localStorage.setItem(OFFLINE_QUEUE_KEY, JSON.stringify(queue))
  }

  async function flushOfflineQueue() {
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
    toast.success('同步已恢复')
  }

  async function pollRemoteState() {
    if (!syncEnabled.value) return

    try {
      const state = await pollSync()
      if (state && state.activeDeviceId !== deviceId.value) {
        remoteState.value = state
        emitRemoteStateChanged(state)
      }
    } catch (e) {
      console.warn('[Sync] poll failed:', e.message)
    }
  }

  async function checkResume() {
    if (!syncEnabled.value) return

    try {
      const state = await resumeSync(deviceId.value)
      if (state && state.musicId) {
        pendingResume.value = state
        emitResumeAvailable(state)
      }
    } catch (e) {
      console.warn('[Sync] resume check failed:', e.message)
    }
  }

  async function fetchDevices() {
    try {
      devices.value = await listDevices()
    } catch (e) {
      console.warn('[Sync] fetch devices failed:', e.message)
    }
  }

  function handleRemoteState(state) {
    if (!state || !state.musicId) return
    if (state.activeDeviceId === deviceId.value) return

    emitRemoteStateChanged(state)
  }

  function connectWebSocket() {
    if (!syncEnabled.value) return

    const token = localStorage.getItem('accessToken')
    if (!token) return

    const protocol = window.location.protocol === 'https:' ? 'wss:' : 'ws:'
    const wsUrl = `${protocol}//${window.location.host}/api/ws/sync?token=${token}&deviceId=${deviceId.value}`

    ws = new WebSocket(wsUrl)

    ws.onopen = () => {
      console.info('[Sync] WebSocket connected')
    }

    ws.onmessage = (event) => {
      try {
        const data = JSON.parse(event.data)
        if (data.type === 'state_changed') {
          handleRemoteState(data.data)
        }
      } catch (e) {
        console.warn('[Sync] WS message parse error:', e)
      }
    }

    ws.onclose = () => {
      console.info('[Sync] WebSocket closed')
      ws = null
      wsReconnectTimer = setTimeout(connectWebSocket, 5000)
    }

    ws.onerror = (e) => {
      console.error('[Sync] WS error:', e)
    }
  }

  function disconnectWebSocket() {
    if (ws) {
      ws.close()
      ws = null
    }
    if (wsReconnectTimer) {
      clearTimeout(wsReconnectTimer)
      wsReconnectTimer = null
    }
  }

  function start() {
    if (!syncEnabled.value) return

    pollTimer = setInterval(pollRemoteState, POLL_INTERVAL_MS)
    checkResume()
    fetchDevices()
    connectWebSocket()

    const handleTimeUpdate = () => {
      if (pushDebounceTimer) clearTimeout(pushDebounceTimer)
      pushDebounceTimer = setTimeout(pushState, PUSH_DEBOUNCE_MS)
    }

    const handlePlayPause = () => {
      pushState()
    }

    player.$on('stateChange', handleTimeUpdate)
    player.$on('play', handlePlayPause)
    player.$on('pause', handlePlayPause)

    return () => {
      player.$off('stateChange', handleTimeUpdate)
      player.$off('play', handlePlayPause)
      player.$off('pause', handlePlayPause)
    }
  }

  function stop() {
    if (pollTimer) {
      clearInterval(pollTimer)
      pollTimer = null
    }
    if (pushDebounceTimer) {
      clearTimeout(pushDebounceTimer)
      pushDebounceTimer = null
    }
    disconnectWebSocket()
  }

  function emitRemoteStateChanged(state) {
    window.dispatchEvent(new CustomEvent('sync:remoteStateChanged', { detail: state }))
  }

  function emitResumeAvailable(state) {
    window.dispatchEvent(new CustomEvent('sync:resumeAvailable', { detail: state }))
  }

  function handleOnline() {
    isOnline.value = true
    flushOfflineQueue()
    connectWebSocket()
  }

  function handleOffline() {
    isOnline.value = false
    disconnectWebSocket()
  }

  onMounted(() => {
    generateDeviceId()
    window.addEventListener('online', handleOnline)
    window.addEventListener('offline', handleOffline)
  })

  onUnmounted(() => {
    stop()
    window.removeEventListener('online', handleOnline)
    window.removeEventListener('offline', handleOffline)
  })

  return {
    deviceId,
    deviceName,
    syncEnabled,
    isOnline,
    remoteState,
    pendingResume,
    devices,
    start,
    stop,
    pushState,
    checkResume,
    fetchDevices
  }
}
"@
Set-Content -Path "g:\GitLocal\lzjGlobalVideo\frontend-vue-web\src\composables\useSync.js" -Value $content -Encoding UTF8
