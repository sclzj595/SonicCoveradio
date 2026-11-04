import { onUnmounted } from 'vue'

const listeners = new Map<string, Array<(...args: unknown[]) => void>>()

function ensureArray(event: string): Array<(...args: unknown[]) => void> {
  return listeners.get(event) || listeners.set(event, []).get(event)!
}

export function useEventBus() {
  function on(event: string, fn: (...args: unknown[]) => void): void {
    if (typeof event !== 'string' || typeof fn !== 'function') return
    const cbs = ensureArray(event)
    cbs.push(fn)
  }

  function once(event: string, fn: (...args: unknown[]) => void): void {
    if (typeof event !== 'string' || typeof fn !== 'function') return
    const wrapper = (...args: unknown[]) => {
      off(event, wrapper)
      fn(...args)
    }
    on(event, wrapper)
  }

  function off(event: string, fn?: (...args: unknown[]) => void): void {
    if (!listeners.has(event)) return
    if (!fn) {
      listeners.delete(event)
      return
    }
    const cbs = listeners.get(event)
    listeners.set(event, cbs.filter((f) => f !== fn))
  }

  function emit(event: string, ...args: unknown[]): void {
    if (!listeners.has(event)) return
    const cbs = [...listeners.get(event)!]
    cbs.forEach((fn) => {
      try { fn(...args) } catch (e) { console.error([EventBus] , e) }
    })
  }

  onUnmounted(() => {
  })

  return { on, once, off, emit }
}

export const Events = {
  PLAYER_SONG_STARTED   : 'player:songStarted',
  PLAYER_SONG_PAUSED    : 'player:songPaused',
  PLAYER_SONG_ENDED     : 'player:songEnded',
  PLAYER_SONG_SKIPPED   : 'player:songSkipped',
  PLAYER_SONG_LIKED     : 'player:songLiked',
  PLAYER_SONG_UNLIKED   : 'player:songUnliked',
  PLAYER_QUEUE_CHANGED  : 'player:queueChanged',
  PLAYER_PROGRESS       : 'player:progress',
  SEARCH_EXECUTED       : 'search:executed',
  SEARCH_HISTORY_ADDED  : 'search:historyAdded',
  USER_LOGIN            : 'user:login',
  USER_LOGOUT           : 'user:logout',
  USER_NETEASE_BOUND    : 'user:neteaseBound',
  USER_NETEASE_UNBOUND  : 'user:neteaseUnbound',
  TOAST_INFO            : 'toast:info',
  TOAST_SUCCESS         : 'toast:success',
  TOAST_ERROR           : 'toast:error',
  PLAY_COUNT            : 'analytics:playCount',
  SKIP_COUNT            : 'analytics:skipCount',
  FAVORITE_COUNT        : 'analytics:favoriteCount',
}

export function busOn(event: string, fn: (...args: unknown[]) => void): void {
  if (typeof event !== 'string' || typeof fn !== 'function') return
  const cbs = ensureArray(event)
  cbs.push(fn)
}

export function busOff(event: string, fn?: (...args: unknown[]) => void): void {
  if (!listeners.has(event)) return
  if (!fn) { listeners.delete(event); return }
  listeners.set(event, listeners.get(event)!.filter((f) => f !== fn))
}

export function busEmit(event: string, ...args: unknown[]): void {
  if (!listeners.has(event)) return
  const cbs = [...listeners.get(event)!]
  cbs.forEach((fn) => { try { fn(...args) } catch (e) { console.error([EventBus] , e) } })
}