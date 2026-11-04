import { defineStore } from 'pinia'
import { ref, computed } from 'vue'
import { getPlayUrl, getNeteasePlayUrl } from '@/api/modules/music'
import { like, unlike, checkLiked } from '@/api/modules/like'
import { recordHistory } from '@/api/modules/history'
import { Events, busEmit } from '@/composables/useEventBus'
import type { Song, PlayUrlResult } from '@/types'

export type PlayMode = 'order' | 'loop' | 'random'

export type PlaybackSpeed = 0.5 | 0.75 | 1.0 | 1.25 | 1.5 | 1.75 | 2.0

export interface PlayerState {
  current: Song | null
  isPlaying: boolean
  currentTime: number
  duration: number
  volume: number
  error: string
  queue: Song[]
  queueIndex: number
  playMode: PlayMode
  isFavorite: boolean
  playbackSpeed: PlaybackSpeed
}

export type PlayerEvent = 'stateChange' | 'play' | 'pause'

export interface StateChangePayload {
  currentTime: number
  duration: number
}

export const usePlayerStore = defineStore('player', () => {
  let audio: HTMLAudioElement | null = null
  let playAbort: AbortController | null = null
  const eventListeners = new Map<PlayerEvent, Array<(...args: unknown[]) => void>>()

  function ensureAudio(): HTMLAudioElement {
    if (!audio) {
      audio = new Audio()
      audio.preload = 'auto'
      audio.volume = volume.value
      audio.playbackRate = playbackSpeed.value
      attachAudioListeners()
    }
    return audio
  }

  const current = ref<Song | null>(null)
  const isPlaying = ref(false)
  const currentTime = ref(0)
  const duration = ref(0)
  const volume = ref(0.8)
  const error = ref('')
  const queue = ref<Song[]>([])
  const queueIndex = ref(-1)
  const playMode = ref<PlayMode>('order')
  const isFavorite = ref(false)
  const playbackSpeed = ref<PlaybackSpeed>(1.0)

  async function loadFavoriteStatus(): Promise<void> {
    if (!current.value) {
      isFavorite.value = false
      return
    }
    const musicId = current.value.musicId || current.value.sourceId
    if (!musicId) {
      isFavorite.value = false
      return
    }
    try {
      const result = await checkLiked(musicId)
      isFavorite.value = result.liked || false
    } catch {
      isFavorite.value = false
    }
  }

  async function toggleFavorite(): Promise<void> {
    if (!current.value) return
    const musicId = current.value.musicId || current.value.sourceId
    if (!musicId) return

    if (isFavorite.value) {
      try {
        await unlike(musicId)
        isFavorite.value = false
        busEmit(Events.PLAYER_SONG_UNLIKED, current.value)
      } catch {}
    } else {
      try {
        await like(musicId)
        isFavorite.value = true
        busEmit(Events.PLAYER_SONG_LIKED, current.value)
      } catch {}
    }
  }

  function on(event: PlayerEvent, fn: (...args: unknown[]) => void): void {
    if (typeof event !== 'string' || typeof fn !== 'function') return
    const listeners = eventListeners.get(event) || []
    if (!listeners.includes(fn)) {
      listeners.push(fn)
      eventListeners.set(event, listeners)
    }
  }

  function off(event: PlayerEvent, fn?: (...args: unknown[]) => void): void {
    if (!eventListeners.has(event)) return
    if (!fn) {
      eventListeners.delete(event)
      return
    }
    const listeners = eventListeners.get(event)
    eventListeners.set(event, listeners.filter(f => f !== fn))
  }

  function emit(event: PlayerEvent, ...args: unknown[]): void {
    const listeners = eventListeners.get(event)
    if (!listeners) return
    listeners.forEach(fn => {
      try { fn(...args) } catch (e) { console.error('[Player Event]', e) }
    })
  }

  function pickRandomIndex(): number {
    if (queue.value.length <= 1) return queueIndex.value
    let r: number
    do { r = Math.floor(Math.random() * queue.value.length) } while (r === queueIndex.value)
    return r
  }

  function playNext(): void {
    if (queue.value.length === 0) return
    if (playMode.value === 'loop') {
      if (queueIndex.value >= 0 && queueIndex.value < queue.value.length) {
        play(queue.value[queueIndex.value])
      }
      return
    }
    if (playMode.value === 'random') {
      queueIndex.value = pickRandomIndex()
      play(queue.value[queueIndex.value])
      return
    }
    if (queueIndex.value < queue.value.length - 1) {
      queueIndex.value++
      play(queue.value[queueIndex.value])
    }
  }

  function attachAudioListeners(): void {
    if (!audio) return
    audio.addEventListener('timeupdate', () => {
      try {
        currentTime.value = audio.currentTime
        emit('stateChange', { currentTime: currentTime.value, duration: duration.value })
      } catch {}
    })
    audio.addEventListener('durationchange', () => {
      try { duration.value = audio.duration || 0 } catch {}
    })
    audio.addEventListener('play', () => {
      try {
        isPlaying.value = true; error.value = ''
        if (current.value) busEmit(Events.PLAYER_SONG_STARTED, current.value)
        emit('play', current.value)
      } catch {}
    })
    audio.addEventListener('pause', () => {
      try {
        isPlaying.value = false
        if (current.value) busEmit(Events.PLAYER_SONG_PAUSED, current.value)
        emit('pause', current.value)
      } catch {}
    })
    audio.addEventListener('ended', () => {
      try {
        isPlaying.value = false
        if (current.value) busEmit(Events.PLAYER_SONG_ENDED, current.value)
      } catch {}
      playNext()
    })
    audio.addEventListener('error', () => {
      try {
        isPlaying.value = false
        error.value = '播放失败，请检查网络或歌曲资源'
      } catch {}
    })
  }

  const progress = computed(() => duration.value > 0 ? (currentTime.value / duration.value) * 100 : 0)

  async function play(song: Song): Promise<void> {
    if (!song) return
    error.value = ''

    if (playAbort) { playAbort.abort(); playAbort = null }

    const isNetease = song.source === 'netease'
    const hasValidId = song.musicId || (isNetease && song.sourceId)
    if (!hasValidId) return

    const idx = queue.value.findIndex(s => {
      if (isNetease) {
        return s.source === 'netease' && s.sourceId === song.sourceId
      }
      return s.musicId === song.musicId
    })
    if (idx >= 0) {
      queueIndex.value = idx
    } else if (queueIndex.value < 0 || !queue.value.length) {
      queueIndex.value = -1
    }

    const ac = new AbortController()
    playAbort = ac
    const signal = ac.signal

    try {
      let urlData: PlayUrlResult
      if (isNetease) {
        urlData = await getNeteasePlayUrl(song.sourceId!)
      } else {
        urlData = await getPlayUrl(song.musicId!)
      }

      if (signal.aborted) return

      if (urlData.url) {
        const a = ensureAudio()
        a.src = urlData.url
        current.value = song
        const musicId = song.musicId || song.sourceId
        console.log('[Player] play() called, musicId:', musicId, 'source:', song.source, 'name:', song.name)
        if (musicId) {
          console.log('[Player] calling recordHistory with:', musicId)
          recordHistory(musicId, { name: song.name, artist: song.artist, coverUrl: song.coverUrl, durationMs: song.duration }).then(() => {
            console.log('[Player] recordHistory success')
          }).catch(e => console.error('[Player] record history failed:', e))
        } else {
          console.warn('[Player] no musicId or sourceId to record')
        }
        await a.play()
        loadFavoriteStatus()
        if (urlData.trial) {
          error.value = '当前为试听片段，完整播放需开通 VIP'
        }
      } else {
        const reason = urlData.reason
        if (reason === 'vip_required') {
          error.value = 'VIP 歌曲，需要开通网易云音乐 VIP 才能播放'
        } else if (reason === 'digital_album_required') {
          error.value = '数字专辑歌曲，需要购买后才能播放'
        } else if (reason === 'trial_only') {
          error.value = '仅可试听前 30 秒'
        } else if (reason === 'no_license') {
          error.value = '该歌曲暂无版权或地区受限，无法播放'
        } else {
          error.value = '暂无可用播放资源'
        }
        if (queue.value.length > 0 && queueIndex.value < queue.value.length - 1) {
          setTimeout(playNext, 1200)
        }
      }
    } catch (e) {
      if (signal.aborted) return
      error.value = e.message || '播放失败'
      console.error('[Player] play failed:', e)
      if (queue.value.length > 0 && queueIndex.value < queue.value.length - 1) {
        setTimeout(playNext, 1200)
      }
    } finally {
      if (playAbort === ac) playAbort = null
    }
  }

  function setQueue(songs: Song[], startIndex = 0): void {
    queue.value = songs || []
    queueIndex.value = songs && songs.length ? startIndex : -1
    busEmit(Events.PLAYER_QUEUE_CHANGED, queue.value, queueIndex.value)
  }

  function next(): void {
    if (queue.value.length === 0) return
    const prevSong = current.value
    if (playMode.value === 'random') {
      queueIndex.value = pickRandomIndex()
      play(queue.value[queueIndex.value])
      if (prevSong) busEmit(Events.PLAYER_SONG_SKIPPED, prevSong, 'random')
      return
    }
    if (queueIndex.value < queue.value.length - 1) {
      queueIndex.value++
      play(queue.value[queueIndex.value])
      if (prevSong) busEmit(Events.PLAYER_SONG_SKIPPED, prevSong, 'forward')
    }
  }

  function prev(): void {
    if (queue.value.length === 0) return
    const prevSong = current.value
    if (queueIndex.value > 0) {
      queueIndex.value--
      play(queue.value[queueIndex.value])
      if (prevSong) busEmit(Events.PLAYER_SONG_SKIPPED, prevSong, 'backward')
    }
  }

  function togglePlayMode(): void {
    const modes: PlayMode[] = ['order', 'loop', 'random']
    const i = modes.indexOf(playMode.value)
    playMode.value = modes[(i + 1) % modes.length]
  }

  function pause(): void { if (audio) audio.pause() }
  function resume(): void { if (audio) audio.play().catch(() => {}) }
  function togglePlay(): void { isPlaying.value ? pause() : resume() }

  function seek(seconds: number): void {
    if (audio) audio.currentTime = Math.max(0, Math.min(seconds, duration.value || 0))
  }

  function seekPercent(pct: number): void {
    if (duration.value > 0 && audio) {
      audio.currentTime = (pct / 100) * duration.value
    }
  }

  function setVolume(v: number): void {
    volume.value = Math.max(0, Math.min(1, v))
    if (audio) audio.volume = volume.value
  }

  function setPlaybackSpeed(speed: PlaybackSpeed): void {
    playbackSpeed.value = speed
    if (audio) audio.playbackRate = speed
  }

  function clearError(): void { error.value = '' }

  function destroy(): void {
    if (playAbort) { playAbort.abort(); playAbort = null }
    if (audio) {
      audio.pause()
      audio.removeAttribute('src')
      audio.load()
      audio = null
    }
    eventListeners.clear()
    current.value = null
    isPlaying.value = false
    currentTime.value = 0
    duration.value = 0
    error.value = ''
    isFavorite.value = false
  }

  return { current, isPlaying, currentTime, duration, volume, progress, error, queue, queueIndex, playMode, isFavorite, playbackSpeed,
    play, pause, resume, togglePlay, seek, seekPercent, setVolume, setPlaybackSpeed, setQueue, next, prev, togglePlayMode, clearError,
    destroy, toggleFavorite, on, off, emit }
})