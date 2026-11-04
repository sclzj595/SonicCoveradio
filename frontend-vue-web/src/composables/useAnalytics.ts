import { ref, onUnmounted } from 'vue'
import { Events, busOn, busOff } from './useEventBus'
import type { Song } from '@/types'

const STORAGE_KEY = 'sc_analytics'

interface SongStats {
  playCount: number
  skipCount: number
  lastPlayed: number | null
}

interface AnalyticsStats {
  [songId: string]: SongStats
}

function loadStats(): AnalyticsStats {
  try { return JSON.parse(localStorage.getItem(STORAGE_KEY) || '{}') } catch { return {} }
}

function saveStats(s: AnalyticsStats): void {
  try { localStorage.setItem(STORAGE_KEY, JSON.stringify(s)) } catch { }
}

export function useAnalytics() {
  const totalPlays = ref(0)
  const totalSkips = ref(0)
  let unsub: Array<() => void> = []

  function onPlay(song: Song): void {
    if (!song) return
    const stats = loadStats()
    const id = song.musicId || song.sourceId || song.id
    if (!id) return
    stats[id] = stats[id] || { playCount: 0, skipCount: 0, lastPlayed: null }
    stats[id].playCount = (stats[id].playCount || 0) + 1
    stats[id].lastPlayed = Date.now()
    totalPlays.value = (totalPlays.value || 0) + 1
    saveStats(stats)
  }

  function onSkip(prevSong: Song): void {
    if (!prevSong) return
    const stats = loadStats()
    const id = prevSong.musicId || prevSong.sourceId || prevSong.id
    if (!id) return
    stats[id] = stats[id] || { playCount: 0, skipCount: 0 }
    stats[id].skipCount = (stats[id].skipCount || 0) + 1
    totalSkips.value = (totalSkips.value || 0) + 1
    saveStats(stats)
  }

  function start(): void {
    unsubscribe()
    busOn(Events.PLAYER_SONG_STARTED, onPlay)
    busOn(Events.PLAYER_SONG_SKIPPED, onSkip)
    unsub = [
      () => busOff(Events.PLAYER_SONG_STARTED, onPlay),
      () => busOff(Events.PLAYER_SONG_SKIPPED, onSkip),
    ]
  }

  function unsubscribe(): void {
    unsub.forEach(fn => fn())
    unsub = []
  }

  function getSongStats(songId: string): SongStats {
    const stats = loadStats()
    return stats[songId] || { playCount: 0, skipCount: 0, lastPlayed: null }
  }

  function getRecentStats(): AnalyticsStats {
    return loadStats()
  }

  onUnmounted(() => unsubscribe())

  return { totalPlays, totalSkips, start, getSongStats, getRecentStats }
}